#include "VkAllocator.h"

#include <utility>

#include <Vex/RHI/Resource.h>

#include <Vex/RHI/Vulkan/VkDebug.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>

namespace vex::vk
{

namespace AllocatorUtils
{

::vk::MemoryPropertyFlags GetMemoryPropsFromLocality(ResourceMemoryLocality locality)
{
    using enum ::vk::MemoryPropertyFlagBits;

    switch (locality)
    {
    case ResourceMemoryLocality::GPUOnly:
        return eDeviceLocal;
    case ResourceMemoryLocality::CPURead:
        return eHostCoherent | eHostVisible | eHostCached;
    case ResourceMemoryLocality::CPUWrite:
        return eHostCoherent | eHostVisible;
    default:
        VEX_LOG(Fatal, "Unable to deduce memory properties from locality");
    }

    std::unreachable();
}

u32 GetBestSuitedMemoryTypeIndex(::vk::PhysicalDevice device, u32 typeFilter, ::vk::MemoryPropertyFlags flags)
{
    ::vk::PhysicalDeviceMemoryProperties memProperties = device.getMemoryProperties();

    for (u32 i = 0; i < memProperties.memoryTypeCount; i++)
    {
        if ((typeFilter & (1 << i)) && (memProperties.memoryTypes[i].propertyFlags & flags) == flags)
        {
            return i;
        }
    }

    VEX_LOG(Fatal, "Unsuitable memory found for flags {:x}", static_cast<u32>(flags));
    return 0;
}

bool IsMemoryTypeIndexMappable(::vk::PhysicalDevice device, u32 memoryTypeIndex)
{
    ::vk::PhysicalDeviceMemoryProperties memProperties = device.getMemoryProperties();

    if (memoryTypeIndex >= memProperties.memoryTypeCount)
    {
        VEX_LOG(Fatal, "Invalid memory type index: {}", memoryTypeIndex);
        return false;
    }

    return static_cast<bool>(memProperties.memoryTypes[memoryTypeIndex].propertyFlags &
                             ::vk::MemoryPropertyFlagBits::eHostVisible);
}

} // namespace AllocatorUtils

VkAllocator::VkAllocator(NonNullPtr<VkGPUContext> ctx)
    : RHIAllocatorBase(ctx->physicalDevice->physicalDevice.getMemoryProperties().memoryTypeCount)
    , ctx{ ctx }
{
    memoryPagesByType.resize(pageInfos.size());
}

VkAllocator::~VkAllocator()
{
    for (u32 i = 0; i < pageInfos.size(); ++i)
    {
        for (auto& [_, value] : memoryPagesByType[i])
        {
            ctx->device->freeMemory(value.first);
        }
    }
    memoryPagesByType.clear();
}

std::pair<::vk::DeviceMemory, Allocation> VkAllocator::AllocateResource(ResourceMemoryLocality memLocality,
                                                                        const ::vk::MemoryRequirements& memReq)
{
    ::vk::MemoryPropertyFlags memPropFlags = AllocatorUtils::GetMemoryPropsFromLocality(memLocality);
    u32 memoryTypeIndex = AllocatorUtils::GetBestSuitedMemoryTypeIndex(ctx->physicalDevice->physicalDevice,
                                                                       memReq.memoryTypeBits,
                                                                       memPropFlags);

    Allocation alloc = Allocate(memReq.size, memReq.alignment, memoryTypeIndex);
    ::vk::DeviceMemory memory = memoryPagesByType[memoryTypeIndex].at(alloc.pageHandle).first;
    return { memory, alloc };
}

void VkAllocator::FreeResource(const Allocation& alloc)
{
    Free(alloc);
}

::vk::DeviceMemory VkAllocator::GetMemoryFromAllocation(const Allocation& allocation)
{
    return memoryPagesByType[allocation.memoryTypeIndex].at(allocation.pageHandle).first;
}

Span<byte> VkAllocator::GetMappedDataFromAllocation(const Allocation& allocation)
{
    Span<byte> fullRange = memoryPagesByType[allocation.memoryTypeIndex].at(allocation.pageHandle).second;
    return { fullRange.data() + allocation.memoryRange.offset, allocation.memoryRange.size };
}

void VkAllocator::OnPageAllocated(PageHandle handle, u32 memoryTypeIndex)
{
    auto& heapList = memoryPagesByType[memoryTypeIndex];
    u64 pageByteSize = pageInfos[memoryTypeIndex][handle].GetByteSize();

    ::vk::MemoryAllocateFlagsInfo allocInfo;
    allocInfo.flags = ::vk::MemoryAllocateFlagBits::eDeviceAddress;

    ::vk::DeviceMemory allocatedMemory = VEX_VK_CHECK <<= ctx->device->allocateMemory(
        { .pNext = &allocInfo, .allocationSize = pageByteSize, .memoryTypeIndex = memoryTypeIndex });

    void* ptr = nullptr;
    if (AllocatorUtils::IsMemoryTypeIndexMappable(ctx->physicalDevice->physicalDevice, memoryTypeIndex))
    {
        ptr = VEX_VK_CHECK <<= ctx->device->mapMemory(allocatedMemory, 0, VK_WHOLE_SIZE);
    }

    SetDebugName(
        *ctx->device,
        allocatedMemory,
        std::format("Allocated Memory Page (type: {}, handle: {})", memoryTypeIndex, handle.GetIndex()).c_str());

    heapList.insert_or_assign(handle,
                              std::make_pair(allocatedMemory, Span<byte>(static_cast<byte*>(ptr), pageByteSize)));
}

void VkAllocator::OnPageFreed(PageHandle handle, u32 memoryTypeIndex)
{
    ctx->device->freeMemory(memoryPagesByType[memoryTypeIndex].at(handle).first);
    memoryPagesByType[memoryTypeIndex].erase(handle);
}

} // namespace vex::vk