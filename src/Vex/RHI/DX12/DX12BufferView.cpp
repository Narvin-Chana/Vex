#include "DX12BufferView.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/DX12/DX12Buffer.h>
#include <Vex/RHI/DX12/DX12DescriptorPool.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>

namespace vex::dx12
{

DX12BufferView::DX12BufferView(NonNullPtr<DX12GPUContext> ctx, DX12Buffer& buffer, const BufferViewDesc& desc)
    : RHIBufferView(*ctx->descriptorPool)
{
    auto& device = ctx->device;

    BufferBindingUsage usage = desc.usage;
    const bool isCBV = usage == BufferBindingUsage::UniformBuffer;
    const bool isSRV = usage == BufferBindingUsage::StructuredBuffer || usage == BufferBindingUsage::ByteAddressBuffer;
    const bool isUAV =
        usage == BufferBindingUsage::RWStructuredBuffer || usage == BufferBindingUsage::RWByteAddressBuffer;
    const bool isAccelerationStructure = desc.isAccelerationStructure;

    VEX_ASSERT(isSRV || isUAV || isCBV || isAccelerationStructure,
               "The bindless view requested for buffer '{}' must be either of type SRV, CBV, UAV or the underlying "
               "buffer should be an Acceleration Structure.",
               buffer.GetDesc().name);

    auto cpuHandle = ctx->descriptorPool->Impl().GetCPUDescriptor(GetBindlessHandle());

    if (isCBV)
    {
        VEX_CHECK(ByteUtil::IsAligned<u64>(desc.region.byteOffset, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT),
                  "DX12 requires that constant buffer locations be aligned to 256. If you want more precise offsets, "
                  "use a raw ByteAddressBuffer to access your resource!");
        D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc{};
        cbvDesc.BufferLocation = buffer.buffer->GetGPUVirtualAddress() + desc.region.byteOffset;
        cbvDesc.SizeInBytes = ByteUtil::AlignUp<u64>(desc.region.GetByteSize(buffer.GetDesc()),
                                                     D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        device->CreateConstantBufferView(&cbvDesc, cpuHandle);
    }
    else if (isSRV)
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};

        switch (usage)
        {
        case BufferBindingUsage::StructuredBuffer:
            srvDesc.Format = DXGI_FORMAT_UNKNOWN;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Buffer.FirstElement = desc.GetFirstElement();
            srvDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            srvDesc.Buffer.StructureByteStride = desc.strideByteSize;
            srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;
            break;
        case BufferBindingUsage::ByteAddressBuffer:
            srvDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Buffer.FirstElement = desc.GetFirstElement();
            srvDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            srvDesc.Buffer.StructureByteStride = 0;
            srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
            break;
        default:
            break;
        }

        device->CreateShaderResourceView(buffer.buffer.Get(), &srvDesc, cpuHandle);
    }
    else if (isAccelerationStructure)
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{
            .Format = DXGI_FORMAT_UNKNOWN,
            .ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE,
            .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
            .RaytracingAccelerationStructure = { .Location = buffer.GetGPUVirtualAddress() },
        };
        device->CreateShaderResourceView(nullptr, &srvDesc, cpuHandle);
    }
    else // if (isUAVView)
    {
        D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{};

        switch (usage)
        {
        case BufferBindingUsage::RWStructuredBuffer:
            uavDesc.Format = DXGI_FORMAT_UNKNOWN;
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
            uavDesc.Buffer.FirstElement = desc.GetFirstElement();
            uavDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            uavDesc.Buffer.StructureByteStride = desc.strideByteSize;
            uavDesc.Buffer.CounterOffsetInBytes = 0;
            uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_NONE;
            break;
        case BufferBindingUsage::RWByteAddressBuffer:
            uavDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
            uavDesc.Buffer.FirstElement = desc.GetFirstElement();
            uavDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            uavDesc.Buffer.StructureByteStride = 0;
            uavDesc.Buffer.CounterOffsetInBytes = 0;
            uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
            break;
        default:
            break;
        }

        device->CreateUnorderedAccessView(buffer.buffer.Get(), nullptr, &uavDesc, cpuHandle);
    }
}

} // namespace vex::dx12
