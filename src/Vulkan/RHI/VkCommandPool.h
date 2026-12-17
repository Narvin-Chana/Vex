#pragma once

#include <Vex/QueueType.h>
#include <Vex/Utility/NonNullPtr.h>


#include <RHI/RHICommandPool.h>

#include <Vulkan/VkCommandQueue.h>
#include <Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkGPUContext;

class VkCommandPool final : public RHICommandPoolBase
{
public:
    VkCommandPool(RHI& rhi,
                  NonNullPtr<VkGPUContext> ctx,
                  const std::array<VkCommandQueue, QueueTypes::Count>& commandQueues);

    virtual NonNullPtr<RHICommandList> GetOrCreateCommandList(QueueType queueType) override;

private:
    NonNullPtr<VkGPUContext> ctx;

    std::array<u32, QueueTypes::Count> queueFamilies;
};

} // namespace vex::vk