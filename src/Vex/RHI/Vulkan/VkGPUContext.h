#pragma once

#include <memory>
#include <vector>

#include <Vex/Core/DeviceSettings.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIAllocator.h>
#include <Vex/RHI/RHIDescriptorPool.h>
#include <Vex/RHI/RHIResourceLayout.h>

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

    std::unique_ptr<RHIAllocator> allocator;
    std::unique_ptr<RHIDescriptorPool> descriptorPool;
    std::unique_ptr<RHIResourceLayout> resourceLayout;
};

} // namespace vex::vk
