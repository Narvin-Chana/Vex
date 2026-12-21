#include "VkTimestampQueryPool.h"

#include <Vex/RHI/Vulkan/VkCommandList.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>

namespace vex::vk
{

VkTimestampQueryPool::VkTimestampQueryPool(NonNullPtr<VkGPUContext> ctx, RHI& rhi)
    : RHITimestampQueryPool(rhi)
    , ctx{ ctx }
{
    queryPool = VEX_VK_CHECK <<= ctx->device->createQueryPoolUnique({
        .queryType = ::vk::QueryType::eTimestamp,
        .queryCount = MaxQueryCount * 2,
    });
}

} // namespace vex::vk

namespace vex
{

double RHITimestampQueryPool::GetTimestampPeriod(QueueType type)
{
    auto& self = Impl();
    // timestampPeriod is in ns/tick
    // TODO: this should be 1e9 / timestampPeriod to be in ticks/second, the result is only correct for a period of 1.
    return self.ctx->physicalDevice->physicalDevice.getProperties().limits.timestampPeriod * 1000000000;
}

} // namespace vex
