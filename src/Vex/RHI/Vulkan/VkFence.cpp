#include "VkFence.h"

#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>

namespace vex::vk
{

namespace VkFence_Internal
{

static ::vk::UniqueSemaphore CreateTimelineSemaphore(::vk::Device device)
{
    ::vk::SemaphoreTypeCreateInfoKHR createInfo{ .semaphoreType = ::vk::SemaphoreType::eTimeline, .initialValue = 0 };
    return VEX_VK_CHECK <<= device.createSemaphoreUnique(::vk::SemaphoreCreateInfo{
               .pNext = &createInfo,
           });
}

} // namespace VkFence_Internal

VkFence::VkFence(::vk::Device device)
    : timelineSemaphore(VkFence_Internal::CreateTimelineSemaphore(device))
    , device(device)
{
}

} // namespace vex::vk

namespace vex
{

u64 RHIFence::GetValue() const
{
    auto& device = Impl().device;
    auto& timelineSemaphore = Impl().timelineSemaphore;
    return VEX_VK_CHECK <<= device.getSemaphoreCounterValue(*timelineSemaphore);
}

void RHIFence::WaitOnCPU(u64 value) const
{
    auto& device = Impl().device;
    auto& timelineSemaphore = Impl().timelineSemaphore;
    ::vk::SemaphoreWaitInfo waitInfo = {
        .flags = ::vk::SemaphoreWaitFlags{},
        .semaphoreCount = 1,
        .pSemaphores = &*timelineSemaphore,
        .pValues = &value,
    };

    // Wait indefinitely for the semaphore to reach the specified value
    VEX_VK_CHECK << device.waitSemaphores(&waitInfo, std::numeric_limits<u64>::max());
}

void RHIFence::SignalOnCPU(u64 value)
{
    auto& device = Impl().device;
    auto& timelineSemaphore = Impl().timelineSemaphore;
    const ::vk::SemaphoreSignalInfo signalInfo = {
        .semaphore = *timelineSemaphore,
        .value = value,
    };

    VEX_VK_CHECK << device.signalSemaphore(&signalInfo);
}

} // namespace vex
