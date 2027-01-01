#include "VkAllocator.h"

#include <utility>

#include <Vex/Core/Resource.h>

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
    : RHIAllocator(ctx->physicalDevice->physicalDevice.getMemoryProperties().memoryTypeCount,
                   ctx->settings->creation.useCustomResourceAllocator ? ctx->settings->creation.allocatorPageSize : 0)
    , ctx{ ctx }
{
    memoryPagesByType.resize(ctx->physicalDevice->physicalDevice.getMemoryProperties().memoryTypeCount);
}

VkAllocator::~VkAllocator()
{
    for (auto& memoryPages : memoryPagesByType)
    {
        for (auto& [_, value] : memoryPages)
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

    const auto [allocation, isNewPage] = pageAllocator.Allocate(memReq.size, memReq.alignment, memoryTypeIndex);
    if (isNewPage)
    {
        CreatePage(allocation);
    }
    return { GetMemoryFromAllocation(allocation), allocation };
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

void VkAllocator::CreatePage(const Allocation& allocation)
{
    const u32 memoryTypeIndex = allocation.memoryTypeIndex;
    u64 pageByteSize = pageAllocator.GetPageByteSize(allocation);

    ::vk::MemoryAllocateFlagsInfo allocInfo;
    allocInfo.flags = ::vk::MemoryAllocateFlagBits::eDeviceAddress;

    ::vk::DeviceMemory allocatedMemory = VEX_VK_CHECK <<= ctx->device->allocateMemory(
        { .pNext = &allocInfo, .allocationSize = pageByteSize, .memoryTypeIndex = memoryTypeIndex });

    void* ptr = nullptr;
    if (AllocatorUtils::IsMemoryTypeIndexMappable(ctx->physicalDevice->physicalDevice, memoryTypeIndex))
    {
        ptr = VEX_VK_CHECK <<= ctx->device->mapMemory(allocatedMemory, 0, VK_WHOLE_SIZE);
    }

    SetDebugName(*ctx,
                 allocatedMemory,
                 std::format("Allocated Memory Page (type: {}, handle: {})",
                             memoryTypeIndex,
                             allocation.pageHandle.GetIndex())
                     .c_str());

    memoryPagesByType[memoryTypeIndex].insert_or_assign(
        allocation.pageHandle,
        std::make_pair(allocatedMemory, Span<byte>(static_cast<byte*>(ptr), pageByteSize)));
}

} // namespace vex::vk

namespace vex
{

void RHIAllocator::FreeResource(const Allocation& allocation)
{
    if (pageAllocator.Free(allocation))
    {
        auto& self = Impl();
        auto& memoryPages = self.memoryPagesByType[allocation.memoryTypeIndex];
        self.ctx->device->freeMemory(memoryPages.at(allocation.pageHandle).first);
        memoryPages.erase(allocation.pageHandle);
    }
}

} // namespace vex
