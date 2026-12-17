#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHITimestampQueryPool.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct RHIDrawResources;
}

namespace vex::vk
{
struct VkGPUContext;

class VkTexture;

class VkCommandList final : public RHICommandList
{
public:
    VkCommandList(NonNullPtr<VkGPUContext> ctx,
                  ::vk::UniqueCommandPool&& commandPool,
                  ::vk::UniqueCommandBuffer&& commandBuffer,
                  QueueType type);

    ::vk::CommandBuffer GetNativeCommandList()
    {
        return *commandBuffer;
    }

    NonNullPtr<VkGPUContext> ctx;
    bool emitGPUScopedEvents = false;
    ::vk::UniqueCommandPool commandPool;
    ::vk::UniqueCommandBuffer commandBuffer;

    bool isRendering = false;

    std::optional<::vk::Viewport> cachedViewport{};
    std::optional<::vk::Rect2D> cachedScissor{};

    std::vector<::vk::ImageMemoryBarrier2> scratchImageBarriers;

    std::optional<::vk::PipelineLayout> currentPipelineLayout{};

    // Vulkan keeps one bound pipeline per bind point.
    ::vk::Pipeline boundGraphicsPipeline;
    ::vk::Pipeline boundComputePipeline;
    ::vk::Pipeline boundRayTracingPipeline;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHICommandList>
{
    using Type = vk::VkCommandList;
};
