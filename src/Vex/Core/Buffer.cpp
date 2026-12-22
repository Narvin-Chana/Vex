#include "Buffer.h"

#include <Vex/Core/Logger.h>
#include <VexMacros.h>

namespace vex
{

BufferDesc BufferDesc::CreateUniformBufferDesc(std::string name, u64 byteSize)
{
    return {
        .name = std::move(name),
        .byteSize = byteSize,
        .usage = BufferUsage::ShaderReadUniform,
        .memoryLocality = ResourceMemoryLocality::CPUWrite,
    };
}

BufferDesc BufferDesc::CreateVertexBufferDesc(std::string name, u64 byteSize, bool canBeAccelerationStructureSource)
{
    Flags usageFlags = BufferUsage::VertexBuffer | BufferUsage::ShaderRead;
    if (canBeAccelerationStructureSource)
    {
        usageFlags |= BufferUsage::BuildAccelerationStructure;
    }
    return {
        .name = std::move(name),
        .byteSize = byteSize,
        .usage = usageFlags,
        .memoryLocality = ResourceMemoryLocality::GPUOnly,
    };
}

BufferDesc BufferDesc::CreateIndexBufferDesc(std::string name,
                                             u64 byteSize,
                                             bool allowShaderRead,
                                             bool canBeAccelerationStructureSource)
{
    Flags usageFlags = BufferUsage::IndexBuffer;
    if (allowShaderRead)
    {
        usageFlags |= BufferUsage::ShaderRead;
    }
    if (canBeAccelerationStructureSource)
    {
        usageFlags |= BufferUsage::BuildAccelerationStructure;
    }
    return {
        .name = std::move(name),
        .byteSize = byteSize,
        .usage = usageFlags,
        .memoryLocality = ResourceMemoryLocality::GPUOnly,
    };
}

BufferDesc BufferDesc::CreateStagingBufferDesc(std::string name, u64 byteSize, Flags<BufferUsage> usageFlags)
{
    return {
        .name = std::move(name),
        .byteSize = byteSize,
        .usage = usageFlags,
        .memoryLocality = ResourceMemoryLocality::CPUWrite,
    };
}

BufferDesc BufferDesc::CreateReadbackBufferDesc(std::string name, u64 byteSize, Flags<BufferUsage> usageFlags)
{
    return {
        .name = std::move(name),
        .byteSize = byteSize,
        .usage = usageFlags,
        .memoryLocality = ResourceMemoryLocality::CPURead,
    };
}

BufferDesc BufferDesc::CreateGenericBufferDesc(std::string name, u64 byteSize, bool readWrite)
{
    Flags usage = BufferUsage::ShaderRead;
    if (readWrite)
    {
        usage |= BufferUsage::ShaderReadWrite;
    }
    return {
        .name = std::move(name),
        .byteSize = byteSize,
        .usage = usage,
        .memoryLocality = ResourceMemoryLocality::GPUOnly,
    };
}

BufferRegion BufferRegion::Resolve(const BufferDesc& desc) const
{
    return BufferRegion{ .byteOffset = byteOffset, .byteSize = GetByteSize(desc) };
}

u64 BufferRegion::GetByteSize(const BufferDesc& desc) const
{
    return byteSize == GBufferWholeSize ? (desc.byteSize - byteOffset) : byteSize;
}

BufferRegion BufferRegion::FullBuffer()
{
    // Default value means full buffer.
    return BufferRegion{};
}

u64 BufferCopyDesc::GetByteSize(const BufferDesc& srcDesc) const
{
    return byteSize == GBufferWholeSize ? (srcDesc.byteSize - srcOffset) : byteSize;
}

} // namespace vex