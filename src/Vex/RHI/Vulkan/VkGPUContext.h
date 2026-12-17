#pragma once

#include <atomic>
#include <vector>

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkCommandQueue;
class VkPhysicalDevice;

struct VkGPUContext
{
    ::vk::UniqueDevice device;
    NonNullPtr<VkPhysicalDevice> physicalDevice;
    ::vk::SurfaceKHR surface;

    NonNullPtr<VkCommandQueue> graphicsPresentQueue;

    std::vector<u32> queueFamilyIndices;

    std::atomic<bool> emitGPUScopedEvents = !VEX_SHIPPING;
};

} // namespace vex::vk
