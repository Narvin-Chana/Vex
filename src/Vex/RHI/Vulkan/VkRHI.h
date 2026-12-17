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
        return *ctx->device;
    }
    const VkCommandQueue& GetCommandQueue(QueueType queueType)
    {
        return queues[std::to_underlying(queueType)];
    }
    ::vk::PhysicalDevice GetNativePhysicalDevice() const;
    ::vk::PipelineCache GetNativePSOCache()
    {
        return *PSOCache;
    }

    void InitWindow(const PlatformWindowHandle& windowHandle);

    void AddDependencyWait(std::vector<::vk::SemaphoreSubmitInfo>& waitSemaphores, SyncToken syncToken);
    SyncToken SubmitToQueue(QueueType queueType,
                            Span<const ::vk::CommandBufferSubmitInfo> commandBuffers,
                            Span<const ::vk::SemaphoreSubmitInfo> waitSemaphores,
                            std::vector<::vk::SemaphoreSubmitInfo> signalSemaphores = {});

    ::vk::UniqueInstance instance;
    ::vk::UniqueDebugUtilsMessengerEXT debugUtilsMessenger;
    ::vk::UniqueSurfaceKHR surface;
    std::unique_ptr<VkGPUContext> ctx;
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
