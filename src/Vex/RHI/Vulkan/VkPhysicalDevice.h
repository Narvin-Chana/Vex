#pragma once

#include <Vex/Core/Types.h>

#include <Vex/RHI/Formats.h>
#include <Vex/RHI/RHIPhysicalDevice.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

class VkPhysicalDevice final : public RHIPhysicalDeviceBase
{
public:
    VkPhysicalDevice(const ::vk::PhysicalDevice& dev, const ::vk::detail::DispatchLoaderDynamic& dispatcher);
    ~VkPhysicalDevice() = default;

    VkPhysicalDevice(const VkPhysicalDevice&) = delete;
    VkPhysicalDevice& operator=(const VkPhysicalDevice&) = delete;

    VkPhysicalDevice(VkPhysicalDevice&&) = default;
    VkPhysicalDevice& operator=(VkPhysicalDevice&&) = default;

    static double GetDeviceVRAMSize(const ::vk::PhysicalDevice& physicalDevice,
                                    const ::vk::detail::DispatchLoaderDynamic& dispatcher);

    ::vk::PhysicalDevice physicalDevice;

    virtual bool IsFeatureSupported(Feature feature) const override;
    virtual bool HasCapability(Capability capability) const override;
    virtual FeatureLevel GetFeatureLevel() const override;
    virtual ResourceBindingTier GetResourceBindingTier() const override;
    virtual ShaderModel GetShaderModel() const override;
    virtual u32 GetMaxLocalConstantsByteSize() const override;
    virtual bool FormatSupportsLinearFiltering(TextureFormat format, bool isSRGB) const override;
    virtual GPUDeviceType GetDeviceType() const override;

    std::string_view GetMaxSupportedSpirVVersion() const;
    std::string_view GetMaxSupportedVulkanVersion() const;
    bool SupportsMinimalRequirements() const override;

    u32 GetVulkanInstanceVersion() const;
    u64 GetMinASScratchAlignment() const;

private:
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