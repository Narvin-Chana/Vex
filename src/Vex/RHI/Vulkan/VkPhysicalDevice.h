#pragma once

#include <Vex/Core/Formats.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIPhysicalDevice.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

class VkPhysicalDevice final : public RHIPhysicalDevice
{
public:
    VkPhysicalDevice(const ::vk::PhysicalDevice& dev, const ::vk::detail::DispatchLoaderDynamic& dispatcher);

    static double GetDeviceVRAMSize(const ::vk::PhysicalDevice& physicalDevice,
                                    const ::vk::detail::DispatchLoaderDynamic& dispatcher);

    ::vk::PhysicalDevice physicalDevice;

    std::string_view GetMaxSupportedSpirVVersion() const;
    std::string_view GetMaxSupportedVulkanVersion() const;

    u32 GetVulkanInstanceVersion() const;
    u64 GetMinASScratchAlignment() const;

    ::vk::PhysicalDeviceProperties deviceProperties;
    ::vk::PhysicalDeviceFeatures deviceFeatures;
    ::vk::PhysicalDeviceVulkan12Features vulkan12Features;
    ::vk::PhysicalDeviceVulkan13Features vulkan13Features;
    ::vk::PhysicalDeviceMeshShaderFeaturesEXT meshShaderFeatures;
    ::vk::PhysicalDeviceRayTracingPipelineFeaturesKHR rayTracingFeatures;
    ::vk::PhysicalDeviceDescriptorIndexingFeatures descriptorIndexingFeatures;
    ::vk::PhysicalDeviceAccelerationStructurePropertiesKHR accelerationStructureProperties;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIPhysicalDevice>
{
    using Type = vk::VkPhysicalDevice;
};
