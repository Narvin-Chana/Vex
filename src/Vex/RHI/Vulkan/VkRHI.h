#pragma once

#include <memory>
#include <utility>

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIFwd.h>

#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkFence.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct PlatformWindowHandle;
} // namespace vex

namespace vex::vk
{

class VkRHI final : public RHI
{
public:
    VkRHI(const PlatformWindowHandle& windowHandle, bool enableGPUDebugLayer, bool enableGPUBasedValidation);
    ~VkRHI();

    ::vk::Instance GetNativeInstance();
    ::vk::Device GetNativeDevice()
    {
        return *device;
    }
    const VkCommandQueue& GetCommandQueue(QueueType queueType)
    {
        return queues[std::to_underlying(queueType)];
    }
    ::vk::PhysicalDevice GetNativePhysicalDevice() const
    {
        return physDevice;
    }
    ::vk::PipelineCache GetNativePSOCache()
    {
        return *PSOCache;
    }

    NonNullPtr<VkGPUContext> GetGPUContext();
    void InitWindow(const PlatformWindowHandle& windowHandle);

    void AddDependencyWait(std::vector<::vk::SemaphoreSubmitInfo>& waitSemaphores, SyncToken syncToken);
    SyncToken SubmitToQueue(QueueType queueType,
                            Span<const ::vk::CommandBufferSubmitInfo> commandBuffers,
                            Span<const ::vk::SemaphoreSubmitInfo> waitSemaphores,
                            std::vector<::vk::SemaphoreSubmitInfo> signalSemaphores = {});

    // TODO: Can't use maybe uninitialized since VkGPUContext has deleted move constructor (which in effect removes
    // VkRHI's defaulted move constructor). Would require using NonNullPtr in VkGPUContext, which causes changes in a
    // lot of places.
    std::unique_ptr<VkGPUContext> ctx;

    struct DispatchRHILifetime
    {
        ~DispatchRHILifetime();
    } dispatch;

    ::vk::UniqueInstance instance;
    ::vk::UniqueDebugUtilsMessengerEXT debugUtilsMessenger;
    ::vk::UniqueSurfaceKHR surface;
    ::vk::UniqueDevice device;
    ::vk::PhysicalDevice physDevice;
    ::vk::UniquePipelineCache PSOCache;

    std::array<VkCommandQueue, QueueTypes::Count> queues;
    std::optional<std::array<VkFence, QueueTypes::Count>> fences;

    // To be submitted when the next submission happens. Avoids submitting with an empty command buffer.
    std::array<std::vector<SyncToken>, QueueTypes::Count> pendingWaits;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHI>
{
    using Type = vk::VkRHI;
};
