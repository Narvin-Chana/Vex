#include "VkPhysicalDevice.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/Vulkan/VkFormats.h>

namespace vex::vk
{

VkPhysicalDevice::VkPhysicalDevice(const ::vk::PhysicalDevice& dev,
                                   const ::vk::detail::DispatchLoaderDynamic& dispatcher)
    : physicalDevice(dev)
{
    info.deviceName = dev.getProperties(dispatcher).deviceName.data();
    info.videoMemoryMB = GetDeviceVRAMSize(dev, dispatcher);

    deviceProperties = physicalDevice.getProperties(dispatcher);
    deviceFeatures = physicalDevice.getFeatures(dispatcher);
    info.deviceType = GetDeviceType();

    // Get vk 1.2 features
    ::vk::PhysicalDeviceFeatures2 features2_vk12;
    features2_vk12.setPNext(&vulkan12Features);
    physicalDevice.getFeatures2(&features2_vk12, dispatcher);

    // Get vk 1.3 features
    ::vk::PhysicalDeviceFeatures2 features2_vk13;
    features2_vk13.setPNext(&vulkan13Features);
    physicalDevice.getFeatures2(&features2_vk13, dispatcher);

    // Get mesh shader features
    ::vk::PhysicalDeviceFeatures2 meshShaderFeatures2;
    meshShaderFeatures2.setPNext(&meshShaderFeatures);
    physicalDevice.getFeatures2(&meshShaderFeatures2, dispatcher);

    // Get ray tracing features
    ::vk::PhysicalDeviceFeatures2 rayTracingFeatures2;
    rayTracingFeatures2.setPNext(&rayTracingFeatures);
    physicalDevice.getFeatures2(&rayTracingFeatures2, dispatcher);

    // Get descriptor indexing features
    ::vk::PhysicalDeviceFeatures2 descriptorIndexingFeatures2;
    descriptorIndexingFeatures2.setPNext(&descriptorIndexingFeatures);
    physicalDevice.getFeatures2(&descriptorIndexingFeatures2, dispatcher);

    // Get acceleration structure properties
    ::vk::PhysicalDeviceProperties2 accelerationStructureProperties2;
    accelerationStructureProperties2.pNext = &accelerationStructureProperties;
    physicalDevice.getProperties2(&accelerationStructureProperties2, dispatcher);
}

double VkPhysicalDevice::GetDeviceVRAMSize(const ::vk::PhysicalDevice& physicalDevice,
                                           const ::vk::detail::DispatchLoaderDynamic& dispatcher)
{
    ::vk::PhysicalDeviceMemoryProperties memoryProperties = physicalDevice.getMemoryProperties(dispatcher);

    double totalDeviceLocalMemoryMB = 0;
    for (u32 i = 0; i < memoryProperties.memoryHeapCount; ++i)
    {
        if (memoryProperties.memoryHeaps[i].flags & ::vk::MemoryHeapFlagBits::eDeviceLocal)
        {
            // Device local implies its VRAM memory
            VkDeviceSize heapSize = memoryProperties.memoryHeaps[i].size;

            // Convert to a more readable format (MB)
            totalDeviceLocalMemoryMB += static_cast<double>(heapSize) / (1024.0 * 1024.0);
        }
    }
    return totalDeviceLocalMemoryMB;
}

std::string_view VkPhysicalDevice::GetMaxSupportedSpirVVersion() const
{
    // Based on Vulkan API version
    if (deviceProperties.apiVersion >= VK_API_VERSION_1_3)
    {
        return "spirv_1_6";
    }
    if (deviceProperties.apiVersion >= VK_API_VERSION_1_2)
    {
        return "spirv_1_5";
    }
    if (deviceProperties.apiVersion >= VK_API_VERSION_1_1)
    {
        return "spirv_1_3";
    }
    return "spirv_1_0";
}

std::string_view VkPhysicalDevice::GetMaxSupportedVulkanVersion() const
{
    if (deviceProperties.apiVersion >= VK_API_VERSION_1_3)
    {
        return "vulkan1.3";
    }
    if (deviceProperties.apiVersion >= VK_API_VERSION_1_2)
    {
        return "vulkan1.2";
    }
    if (deviceProperties.apiVersion >= VK_API_VERSION_1_1)
    {
        return "vulkan1.1";
    }
    return "vulkan1.0";
}

u32 VkPhysicalDevice::GetVulkanInstanceVersion() const
{
    return deviceProperties.apiVersion;
}

u64 VkPhysicalDevice::GetMinASScratchAlignment() const
{
    return accelerationStructureProperties.minAccelerationStructureScratchOffsetAlignment;
}

} // namespace vex::vk

namespace vex
{

bool RHIPhysicalDevice::IsFeatureSupported(Feature feature) const
{
    const auto& self = Impl();
    switch (feature)
    {
    case Feature::MeshShader:
        return self.meshShaderFeatures.meshShader && self.meshShaderFeatures.taskShader;
    case Feature::RayTracing:
        return self.rayTracingFeatures.rayTracingPipeline;
    case Feature::DepthBounds:
        return self.deviceFeatures.depthBounds;
    case Feature::LogicOp:
        return self.deviceFeatures.logicOp;
    case Feature::AlphaBlendFactor:
    case Feature::IndependentFrontAndBackStencilRef:
        return true;
    default:
        VEX_LOG(Fatal, "Unable to determine feature support for {}", feature);
        return false;
    }
}

bool RHIPhysicalDevice::HasCapability(Capability capability) const
{
    switch (capability)
    {
    case Capability::MipGeneration:
        // Vk can use vkCmdBlitImage to generate mips.
        return true;
    case Capability::PresentResetsBackBufferToUndefined:
        // Vk swapchain present will reset the backbuffer to the undefined state.
        return true;
    case Capability::LogicOpWithIndependentColorWriteMasks:
        return true;
    default:
        VEX_LOG(Fatal, "Unable to determine capbility support for {}", capability);
        return false;
    }
}

FeatureLevel RHIPhysicalDevice::GetFeatureLevel() const
{
    const auto& self = Impl();
    bool supportsLevel12_2 =
        // Vulkan 1.3 features that correspond to FL 12_2 requirements
        self.vulkan13Features.synchronization2 && self.vulkan13Features.dynamicRendering;

    bool supportsLevel12_1 =
        // Vulkan 1.2 features that correspond to FL 12_1 requirements
        self.vulkan12Features.bufferDeviceAddress && self.vulkan12Features.descriptorIndexing &&
        self.vulkan12Features.shaderSampledImageArrayNonUniformIndexing;

    // Return highest supported feature level
    if (supportsLevel12_2)
    {
        return FeatureLevel::Level_12_2;
    }
    if (supportsLevel12_1)
    {
        return FeatureLevel::Level_12_1;
    }
    return FeatureLevel::Level_12_0;
}

ResourceBindingTier RHIPhysicalDevice::GetResourceBindingTier() const
{
    const auto& self = Impl();
    // Determine resource binding tier based on device limits
    const ::vk::PhysicalDeviceLimits& limits = self.deviceProperties.limits;

    // Tier 3: High-end hardware with large binding count support
    if (limits.maxPerStageDescriptorSamplers >= 16 && limits.maxPerStageDescriptorUniformBuffers >= 14 &&
        limits.maxPerStageDescriptorStorageBuffers >= 64 && limits.maxPerStageDescriptorSampledImages >= 128 &&
        limits.maxPerStageDescriptorStorageImages >= 64 && limits.maxDescriptorSetSamplers >= 128 &&
        limits.maxDescriptorSetUniformBuffers >= 72 && limits.maxDescriptorSetStorageBuffers >= 128 &&
        limits.maxDescriptorSetSampledImages >= 256 && limits.maxDescriptorSetStorageImages >= 64)
    {
        return ResourceBindingTier::ResourceTier3;
    }
    // Tier 2: Mid-range hardware
    if (limits.maxPerStageDescriptorSamplers >= 16 && limits.maxPerStageDescriptorUniformBuffers >= 12 &&
        limits.maxPerStageDescriptorStorageBuffers >= 16 && limits.maxPerStageDescriptorSampledImages >= 64 &&
        limits.maxPerStageDescriptorStorageImages >= 8)
    {
        return ResourceBindingTier::ResourceTier2;
    }
    // Tier 1: Basic hardware
    return ResourceBindingTier::ResourceTier1;
}

ShaderModel RHIPhysicalDevice::GetShaderModel() const
{
    const auto& self = Impl();
    // Map Vulkan version to feature level
    u32 majorVersion = VK_API_VERSION_MAJOR(self.deviceProperties.apiVersion);
    u32 minorVersion = VK_API_VERSION_MINOR(self.deviceProperties.apiVersion);

    // Start with base level based on Vulkan version
    ShaderModel maxShaderModel = ShaderModel::SM_6_0;

    // Vulkan 1.1 supports SM 6.0
    if (majorVersion > 1 || (majorVersion == 1 && minorVersion >= 1))
    {
        maxShaderModel = ShaderModel::SM_6_0;
    }

    // Vulkan 1.2 supports SM 6.2 (with extensions)
    if (majorVersion > 1 || (majorVersion == 1 && minorVersion >= 2))
    {
        maxShaderModel = ShaderModel::SM_6_2;

        // SM 6.4 with buffer device address
        if (self.vulkan12Features.bufferDeviceAddress)
        {
            maxShaderModel = ShaderModel::SM_6_4;
        }

        // SM 6.5 with ray tracing support
        if (IsFeatureSupported(Feature::RayTracing))
        {
            maxShaderModel = ShaderModel::SM_6_5;
        }
    }

    // Vulkan 1.3 adds support for SM 6.6
    if (majorVersion > 1 || (majorVersion == 1 && minorVersion >= 3))
    {
        maxShaderModel = ShaderModel::SM_6_6;

        // SM 6.7 with dynamic rendering
        if (self.vulkan13Features.dynamicRendering)
        {
            maxShaderModel = ShaderModel::SM_6_7;
        }
    }

    // Vulkan mesh shader extension requires SM 6.8
    if (IsFeatureSupported(Feature::MeshShader))
    {
        maxShaderModel = ShaderModel::SM_6_8;
    }

    return maxShaderModel;
}

u32 RHIPhysicalDevice::GetMaxLocalConstantsByteSize() const
{
    const auto& self = Impl();
    return std::min<u32>(self.deviceProperties.limits.maxPushConstantsSize, GMaxTheoreticalLocalConstantsByteSize);
}

u64 RHIPhysicalDevice::GetMinStorageBufferOffsetAlignment() const
{
    return Impl().deviceProperties.limits.minStorageBufferOffsetAlignment;
}

bool RHIPhysicalDevice::FormatSupportsLinearFiltering(TextureFormat format, bool isSRGB) const
{
    const auto& self = Impl();
    ::vk::FormatProperties formatProperties =
        self.physicalDevice.getFormatProperties(vk::TextureFormatToVulkan(format, isSRGB));
    return !!(formatProperties.optimalTilingFeatures & ::vk::FormatFeatureFlagBits::eSampledImageFilterLinear);
}

GPUDeviceType RHIPhysicalDevice::GetDeviceType() const
{
    const auto& self = Impl();
    switch (self.deviceProperties.deviceType)
    {
    case ::vk::PhysicalDeviceType::eDiscreteGpu:
        return GPUDeviceType::Discrete;
    case ::vk::PhysicalDeviceType::eIntegratedGpu:
        return GPUDeviceType::Integrated;
    default:
        return GPUDeviceType::Other;
    }
}

bool RHIPhysicalDevice::SupportsMinimalRequirements() const
{
    const auto& self = Impl();
    bool supportsBindless = self.descriptorIndexingFeatures.shaderSampledImageArrayNonUniformIndexing &&
                            self.descriptorIndexingFeatures.descriptorBindingSampledImageUpdateAfterBind &&
                            self.descriptorIndexingFeatures.shaderUniformBufferArrayNonUniformIndexing &&
                            self.descriptorIndexingFeatures.descriptorBindingUniformBufferUpdateAfterBind &&
                            self.descriptorIndexingFeatures.shaderStorageBufferArrayNonUniformIndexing &&
                            self.descriptorIndexingFeatures.descriptorBindingStorageBufferUpdateAfterBind;
    if (!supportsBindless)
    {
        return false;
    }

    if (self.deviceProperties.apiVersion < VK_API_VERSION_1_3)
    {
        return false;
    }
    return true;
}

} // namespace vex
