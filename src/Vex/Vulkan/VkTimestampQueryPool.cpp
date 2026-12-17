#include "VkTimestampQueryPool.h"

#include <Vex/Vulkan/VkCommandList.h>
#include <Vex/Vulkan/VkErrorHandler.h>
#include <Vex/Vulkan/VkGPUContext.h>
#include <Vex/Vulkan/VkPhysicalDevice.h>

namespace vex::vk
{

double VkTimestampQueryPool::GetTimestampPeriod(QueueType type)
{
    // timestampPeriod is in ns/tick
    return ctx->physicalDevice->physicalDevice.getProperties().limits.timestampPeriod * 1000000000;
}

VkTimestampQueryPool::VkTimestampQueryPool(NonNullPtr<VkGPUContext> ctx, RHI& rhi, RHIAllocator& allocator)
    : RHITimestampQueryPoolBase(rhi, allocator)
    , ctx{ ctx }
{
    queryPool = VEX_VK_CHECK <<= ctx->device->createQueryPoolUnique({
        .queryType = ::vk::QueryType::eTimestamp,
        .queryCount = MaxInFlightQueriesCount * 2,
    });
}

} // namespace vex::vk
