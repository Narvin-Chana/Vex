#include "DX12Buffer.h"

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Platform.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <VexMacros.h>

#include <Vex/RHI/DX12/DX12Allocator.h>
#include <Vex/RHI/DX12/DX12Debug.h>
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

    // Use tight alignment if available to reduce alignment padding costs.
    if (ctx->settings->creation.useCustomResourceAllocator && ctx->physicalDevice->SupportsTightAlignment())
    {
        bufferDesc.Flags |= D3D12_RESOURCE_FLAG_USE_TIGHT_ALIGNMENT;
    }

    allocation = allocator.Impl().AllocateResource(buffer, bufferDesc, desc.memoryLocality, forcedAlignment);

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

    SetDebugName(*ctx, buffer.Get(), std::format("Buffer: {}", desc.name));
}

} // namespace vex::dx12
