#pragma once

#include <Vex/Core/Types.h>

#include <Vex/RHI/QueueType.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkCommandQueue
{
    QueueTypes::Value type = QueueTypes::Invalid;
    u32 family = 0;
    ::vk::Queue queue;
};

} // namespace vex::vk
