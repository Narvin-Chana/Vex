#pragma once

#include <vector>

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/DeviceSettings.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkCommandQueue;
class VkPhysicalDevice;

struct VkGPUContext
{
    ::vk::UniqueDevice device;
    NonNullPtr<VkPhysicalDevice> physicalDevice;
    NonNullPtr<DeviceSettings> settings;
    ::vk::SurfaceKHR surface;

    NonNullPtr<VkCommandQueue> graphicsPresentQueue;

    std::vector<u32> queueFamilyIndices;
};

} // namespace vex::vk
