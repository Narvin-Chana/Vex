#include "VkCommandPool.h"

#include <Vex/Core/Utility/Formattable.h>

#include <Vex/RHI/RHIImpl/RHIFence.h>

#include <Vex/RHI/Vulkan/VkCommandList.h>
#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkRHI.h>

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

NonNullPtr<RHICommandList> RHICommandPool::GetOrCreateCommandList(QueueType queueType)
{
    const std::scoped_lock lock{ *mutex };

    RHICommandList* cmdListPtr;

    auto& commandLists = GetCommandLists(queueType);
    if (auto res = std::ranges::find_if(commandLists,
                                        [](const std::unique_ptr<RHICommandList>& cmdList)
                                        { return cmdList->GetState() == RHICommandListState::Available; });
        res != commandLists.end())
    {
        cmdListPtr = res->get();
    }
    else
    {
        ::vk::UniqueCommandPool commandPool = VEX_VK_CHECK <<= Impl().ctx->device->createCommandPoolUnique({
            .flags = ::vk::CommandPoolCreateFlagBits::eResetCommandBuffer,
            .queueFamilyIndex = Impl().queueFamilies[queueType],
        });
        auto allocatedBuffers = VEX_VK_CHECK <<= Impl().ctx->device->allocateCommandBuffersUnique({
            .commandPool = *commandPool,
            .level = ::vk::CommandBufferLevel::ePrimary,
            .commandBufferCount = 1,
        });
        ::vk::UniqueCommandBuffer newBuffer = std::move(allocatedBuffers[0]);

        commandLists.push_back(
            std::make_unique<vk::VkCommandList>(Impl().ctx, std::move(commandPool), std::move(newBuffer), queueType));
        cmdListPtr = commandLists.back().get();
        VEX_LOG(Verbose, "Created new commandlist for queue {}", queueType);
    }

    VEX_ASSERT(cmdListPtr != nullptr);
    cmdListPtr->SetState(RHICommandListState::Recording);

    return NonNullPtr(cmdListPtr);
}

} // namespace vex
