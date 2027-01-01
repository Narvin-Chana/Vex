#include "VkBuffer.h"

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Utility/Formattable.h>

#include <Vex/RHI/Vulkan/VkAllocator.h>
#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkDebug.h>
#include <Vex/RHI/Vulkan/VkDescriptorPool.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>

namespace vex::vk
{
static ::vk::BufferUsageFlags GetVkBufferUsageFromDesc(const BufferDesc& desc)
{
    using enum ::vk::BufferUsageFlagBits;
    ::vk::BufferUsageFlags flags = eTransferSrc | eShaderDeviceAddress;
    if (desc.usage & BufferUsage::ShaderReadUniform)
    {
        flags |= eUniformBuffer;
    }
    if (desc.usage & (BufferUsage::ShaderReadWrite | BufferUsage::ShaderRead | BufferUsage::AccelerationStructure |
                      BufferUsage::Scratch))
    {
        flags |= eStorageBuffer;
    }
    if (desc.usage & BufferUsage::VertexBuffer)
    {
        flags |= eVertexBuffer;
    }
    if (desc.usage & BufferUsage::IndexBuffer)
    {
        flags |= eIndexBuffer;
    }
    if (desc.usage & BufferUsage::IndirectArgs)
    {
        flags |= eIndirectBuffer;
    }
    if (desc.usage & BufferUsage::AccelerationStructure)
    {
        flags |= eAccelerationStructureStorageKHR;
    }
    if (desc.usage & BufferUsage::ShaderTable)
    {
        flags |= eShaderBindingTableKHR;
    }
    if (desc.usage & BufferUsage::BuildAccelerationStructure)
    {
        flags |= eAccelerationStructureBuildInputReadOnlyKHR;
    }
    return flags;
}

VkBuffer::VkBuffer(NonNullPtr<VkGPUContext> ctx, RHIAllocator& allocator, const BufferDesc& desc)
    : RHIBuffer{ allocator, desc }
    , ctx{ ctx }
{
    auto bufferUsage = GetVkBufferUsageFromDesc(desc);

    if (desc.memoryLocality == ResourceMemoryLocality::GPUOnly ||
        desc.memoryLocality == ResourceMemoryLocality::CPURead)
    {
        // Needs to get its data from somewhere. Will therefore always need a transfer dest usage
        bufferUsage |= ::vk::BufferUsageFlagBits::eTransferDst;
    }

    const bool needsConcurrent = ctx->queueFamilyIndices.size() > 1;
    buffer = VEX_VK_CHECK <<= ctx->device->createBufferUnique(::vk::BufferCreateInfo{
        .size = desc.byteSize,
        .usage = bufferUsage,
        .sharingMode = needsConcurrent ? ::vk::SharingMode::eConcurrent : ::vk::SharingMode::eExclusive,
        .queueFamilyIndexCount = needsConcurrent ? static_cast<u32>(ctx->queueFamilyIndices.size()) : 0,
        .pQueueFamilyIndices = needsConcurrent ? ctx->queueFamilyIndices.data() : nullptr,
    });

    ::vk::MemoryRequirements reqs = ctx->device->getBufferMemoryRequirements(*buffer);
    if (desc.usage & BufferUsage::Scratch)
    {
        // RT scratch buffers have a higher alignment requirement, which the memory requirements do not include.
        reqs.alignment = std::max<u64>(reqs.alignment, ctx->physicalDevice->GetMinASScratchAlignment());
    }

#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    auto [memory, newAllocation] = allocator.Impl().AllocateResource(desc.memoryLocality, reqs);
    allocation = newAllocation;
    VEX_VK_CHECK << ctx->device->bindBufferMemory(*buffer, memory, allocation.memoryRange.offset);
#else
    // TODO(https://trello.com/c/4CKvUpd2): Fix the non-custom allocator buffer codepath for VkBuffers.
    ::vk::MemoryPropertyFlags memPropFlags = AllocatorUtils::GetMemoryPropsFromLocality(desc.memoryLocality);
    memory = VEX_VK_CHECK <<= ctx->device->allocateMemoryUnique(
        { .allocationSize = reqs.size,
          .memoryTypeIndex = AllocatorUtils::GetBestSuitedMemoryTypeIndex(ctx->physicalDevice->physicalDevice,
                                                                          reqs.memoryTypeBits,
                                                                          memPropFlags) });

    SetDebugName(*ctx, *memory, std::format("Memory: {}", desc.name).c_str());
    VEX_VK_CHECK << ctx->device->bindBufferMemory(*buffer, *memory, 0);
#endif

    if (IsMappable())
    {
#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
        mappedData = allocator.Impl().GetMappedDataFromAllocation(allocation);
#else
        void* ptr = VEX_VK_CHECK <<= ctx->device->mapMemory(*memory, 0, VK_WHOLE_SIZE);
        mappedData = { static_cast<byte*>(ptr), desc.byteSize };
#endif
    }

    SetDebugName(*ctx, *buffer, std::format("Buffer: {}", desc.name).c_str());
}

::vk::Buffer VkBuffer::GetNativeBuffer() const
{
    return *buffer;
}

::vk::DeviceAddress VkBuffer::GetDeviceAddress() const
{
    ::vk::BufferDeviceAddressInfo info{ .buffer = *buffer };
    return VEX_VK_CHECK <<= ctx->device->getBufferAddress(info);
}

} // namespace vex::vk

namespace vex
{

void RHIBuffer::AllocateBindlessHandle(RHIDescriptorPool& descriptorPool,
                                       BindlessHandle handle,
                                       const BufferViewDesc& viewDesc)
{
    descriptorPool.Impl().GetBindlessSet().UpdateDescriptor(handle,
                                                            viewDesc.usage == BufferBindingUsage::UniformBuffer
                                                                ? ::vk::DescriptorType::eUniformBuffer
                                                                : ::vk::DescriptorType::eStorageBuffer,
                                                            ::vk::DescriptorBufferInfo{
                                                                .buffer = *Impl().buffer,
                                                                .offset = viewDesc.region.byteOffset,
                                                                .range = viewDesc.region.GetByteSize(desc),
                                                            });
}

} // namespace vex
