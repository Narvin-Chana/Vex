#pragma once

#include <Vex/Core/QueueType.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHICommandPool.h>

#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkGPUContext;

class VkCommandPool final : public RHICommandPool
{
public:
    VkCommandPool(RHI& rhi,
                  NonNullPtr<VkGPUContext> ctx,
                  const std::array<VkCommandQueue, QueueTypes::Count>& commandQueues);

    NonNullPtr<VkGPUContext> ctx;

    std::array<u32, QueueTypes::Count> queueFamilies;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHICommandPool>
{
    using Type = vk::VkCommandPool;
};
