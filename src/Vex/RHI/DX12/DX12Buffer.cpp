#include "DX12Buffer.h"

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Platform.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <VexMacros.h>

#include <Vex/RHI/DX12/DX12Allocator.h>
#include <Vex/RHI/DX12/DX12DescriptorPool.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>

namespace vex::dx12
{

DX12Buffer::DX12Buffer(NonNullPtr<DX12GPUContext> ctx, RHIAllocator& allocator, const BufferDesc& desc)
    : RHIBuffer(allocator, desc)
    , ctx(ctx)
{
    u64 size = desc.byteSize;
    u64 forcedAlignment = 0;

    if (desc.usage & BufferUsage::ShaderReadUniform)
    {
        // Constant buffers need to be aligned to 256.
        forcedAlignment = std::max<u64>(forcedAlignment, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        // Force size to 256 alignment, in order to avoid issues later on when creating CBVs (CBVs must be 256 bytes
        // aligned).
        size = ByteUtil::AlignUp<u64>(size, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
    }

    CD3DX12_RESOURCE_DESC1 bufferDesc = CD3DX12_RESOURCE_DESC1::Buffer(
        size,
        desc.usage.IsSet(BufferUsage::ShaderReadWrite) || desc.usage.IsSet(BufferUsage::AccelerationStructure) ||
                desc.usage.IsSet(BufferUsage::Scratch)
            ? D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS
            : D3D12_RESOURCE_FLAG_NONE);
    if (desc.usage & BufferUsage::AccelerationStructure)
    {
        bufferDesc.Flags |= D3D12_RESOURCE_FLAG_RAYTRACING_ACCELERATION_STRUCTURE;
        // RT acceleration structures have a higher alignment requirement, for some reason GetResourceAllocationInfo3,
        // does not return the correct alignment.
        forcedAlignment = std::max<u64>(forcedAlignment, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT);
    }

    if (desc.usage & BufferUsage::Scratch)
    {
        // RT scratch buffers have a higher alignment requirement, for some reason GetResourceAllocationInfo3,
        // does not return the correct alignment.
        forcedAlignment = std::max<u64>(forcedAlignment, D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BYTE_ALIGNMENT);
    }

    if (desc.usage & BufferUsage::ShaderTable)
    {
        // RT Shader Tables should follow D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT.
        forcedAlignment = std::max<u64>(forcedAlignment, D3D12_RAYTRACING_SHADER_TABLE_BYTE_ALIGNMENT);
    }

    CD3DX12_HEAP_PROPERTIES heapProps;

    if (desc.memoryLocality == ResourceMemoryLocality::CPURead)
    {
        heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_READBACK);
    }
    else if (desc.memoryLocality == ResourceMemoryLocality::CPUWrite)
    {
        heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
    }
    else
    {
        heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
    }

    // Use tight alignment if available to reduce alignment padding costs.
    if (VEX_USE_CUSTOM_RESOURCE_ALLOCATOR && ctx->physicalDevice->SupportsTightAlignment())
    {
        bufferDesc.Flags |= D3D12_RESOURCE_FLAG_USE_TIGHT_ALIGNMENT;
    }

#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    allocation = allocator.Impl().AllocateResource(buffer, bufferDesc, desc.memoryLocality, forcedAlignment);
#else
    chk << ctx->device->CreateCommittedResource3(&heapProps,
                                                 D3D12_HEAP_FLAG_NONE,
                                                 &bufferDesc,
                                                 D3D12_BARRIER_LAYOUT_UNDEFINED,
                                                 nullptr,
                                                 nullptr,
                                                 0,
                                                 nullptr,
                                                 IID_PPV_ARGS(&buffer));
#endif

    if (IsMappable())
    {
        void* ptr = nullptr;
        D3D12_RANGE range{
            .Begin = 0,
            .End = desc.byteSize,
        };
        chk << buffer->Map(0, &range, &ptr);
        mappedData = std::span{ static_cast<byte*>(ptr), range.End };
        // The buffer will remain mapped until destruction, where DX12 cleanup will automatically unmap.
        // Meaning we don't have to ever call Unmap.
    }

    if (ctx->settings->creation.enableNamedGPUResources)
    {
        chk << buffer->SetName(PlatformUtil::StringToWString(std::format("Buffer: {}", desc.name)).data());
    }
}

D3D12_VERTEX_BUFFER_VIEW DX12Buffer::GetVertexBufferView(const BufferViewDesc& view) const
{
    return D3D12_VERTEX_BUFFER_VIEW{
        .BufferLocation = GetGPUVirtualAddress() + view.region.byteOffset,
        .SizeInBytes = static_cast<u32>(view.region.GetByteSize(desc)),
        .StrideInBytes = view.strideByteSize,
    };
}

D3D12_INDEX_BUFFER_VIEW DX12Buffer::GetIndexBufferView(const IndexBufferViewDesc& view) const
{
    DXGI_FORMAT format;
    switch (view.format)
    {
    case IndexFormat::U16:
        format = DXGI_FORMAT_R16_UINT;
        break;
    case IndexFormat::U32:
        format = DXGI_FORMAT_R32_UINT;
        break;
    default:
        VEX_LOG(Fatal,
                "DX12RHI: DX12Buffer's IndexBufferView cannot be created with a stride different than 2 or 4 bytes.");
    }
    return D3D12_INDEX_BUFFER_VIEW{
        .BufferLocation = GetGPUVirtualAddress() + view.region.byteOffset,
        .SizeInBytes = static_cast<u32>(view.region.GetByteSize(desc)),
        .Format = format,
    };
}

} // namespace vex::dx12

namespace vex
{

void RHIBuffer::AllocateBindlessHandle(RHIDescriptorPool& descriptorPool,
                                       BindlessHandle handle,
                                       const BufferViewDesc& viewDesc)
{
    auto& self = Impl();
    auto& device = self.ctx->device;
    auto& buffer = self.buffer;

    BufferBindingUsage usage = viewDesc.usage;
    const bool isCBV = usage == BufferBindingUsage::UniformBuffer;
    const bool isSRV = usage == BufferBindingUsage::StructuredBuffer || usage == BufferBindingUsage::ByteAddressBuffer;
    const bool isUAV =
        usage == BufferBindingUsage::RWStructuredBuffer || usage == BufferBindingUsage::RWByteAddressBuffer;
    const bool isAccelerationStructure = viewDesc.isAccelerationStructure;

    VEX_ASSERT(isSRV || isUAV || isCBV || isAccelerationStructure,
               "The bindless view requested for buffer '{}' must be either of type SRV, CBV, UAV or the underlying "
               "buffer should be an Acceleration Structure.",
               desc.name);

    auto cpuHandle = descriptorPool.Impl().GetCPUDescriptor(handle);

    if (isCBV)
    {
        VEX_CHECK(ByteUtil::IsAligned<u64>(viewDesc.region.byteOffset, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT),
                  "DX12 requires that constant buffer locations be aligned to 256. If you want more precise offsets, "
                  "use a raw ByteAddressBuffer to access your resource!");
        D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc{};
        cbvDesc.BufferLocation = buffer->GetGPUVirtualAddress() + viewDesc.region.byteOffset;
        cbvDesc.SizeInBytes =
            ByteUtil::AlignUp<u64>(viewDesc.region.GetByteSize(desc), D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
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
            srvDesc.Buffer.FirstElement = viewDesc.GetFirstElement();
            srvDesc.Buffer.NumElements = viewDesc.GetElementCount(desc);
            srvDesc.Buffer.StructureByteStride = viewDesc.strideByteSize;
            srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;
            break;
        case BufferBindingUsage::ByteAddressBuffer:
            srvDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Buffer.FirstElement = viewDesc.GetFirstElement();
            srvDesc.Buffer.NumElements = viewDesc.GetElementCount(desc);
            srvDesc.Buffer.StructureByteStride = 0;
            srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
            break;
        default:
            break;
        }

        device->CreateShaderResourceView(buffer.Get(), &srvDesc, cpuHandle);
    }
    else if (isAccelerationStructure)
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{
            .Format = DXGI_FORMAT_UNKNOWN,
            .ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE,
            .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
            .RaytracingAccelerationStructure = { .Location = self.GetGPUVirtualAddress() },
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
            uavDesc.Buffer.FirstElement = viewDesc.GetFirstElement();
            uavDesc.Buffer.NumElements = viewDesc.GetElementCount(desc);
            uavDesc.Buffer.StructureByteStride = viewDesc.strideByteSize;
            uavDesc.Buffer.CounterOffsetInBytes = 0;
            uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_NONE;
            break;
        case BufferBindingUsage::RWByteAddressBuffer:
            uavDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
            uavDesc.Buffer.FirstElement = viewDesc.GetFirstElement();
            uavDesc.Buffer.NumElements = viewDesc.GetElementCount(desc);
            uavDesc.Buffer.StructureByteStride = 0;
            uavDesc.Buffer.CounterOffsetInBytes = 0;
            uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
            break;
        default:
            break;
        }

        device->CreateUnorderedAccessView(buffer.Get(), nullptr, &uavDesc, cpuHandle);
    }
}

} // namespace vex
