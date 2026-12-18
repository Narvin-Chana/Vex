#include "VkCommandPool.h"

#include <Vex/RHI/Vulkan/VkCommandList.h>
#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkDebug.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>

namespace vex::vk
{

VkCommandPool::VkCommandPool(RHI& rhi,
                             NonNullPtr<VkGPUContext> ctx,
                             const std::array<VkCommandQueue, QueueTypes::Count>& commandQueues)
    : RHICommandPool{ rhi }
    , ctx{ ctx }
{
    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        queueFamilies[i] = commandQueues[i].family;
    }
}

} // namespace vex::vk

namespace vex
{

std::unique_ptr<RHICommandList> RHICommandPool::CreateCommandList(QueueType queueType, std::string_view name)
{
    auto& self = Impl();
    ::vk::UniqueCommandPool commandPool = VEX_VK_CHECK <<= self.ctx->device->createCommandPoolUnique({
        .flags = ::vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
        .queueFamilyIndex = self.queueFamilies[queueType],
    });
    auto allocatedBuffers = VEX_VK_CHECK <<= self.ctx->device->allocateCommandBuffersUnique({
        .commandPool = *commandPool,
        .level = ::vk::CommandBufferLevel::ePrimary,
        .commandBufferCount = 1,
    });
    ::vk::UniqueCommandBuffer commandBuffer = std::move(allocatedBuffers[0]);
    vk::SetDebugName(*self.ctx, *commandBuffer, std::string(name).c_str());

    return std::make_unique<vk::VkCommandList>(self.ctx, std::move(commandPool), std::move(commandBuffer), queueType);
}

} // namespace vex
