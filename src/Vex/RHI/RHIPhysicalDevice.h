#pragma once

#include <string>

#include <Vex/Core/Types.h>

#include <Vex/RHI/Formats.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

// Device-specific features that could or could not exist, depends on the user's GPU model.
enum class Feature : u8
{
    MeshShader,
    RayTracing,
    DepthBounds,
    LogicOp,
};

// Graphics API implementation differences, depends on what the API allows for.
enum class Capability : u8
{
    MipGeneration,
    PresentResetsBackBufferToUndefined,
};

enum class GPUDeviceType : u8
{
    Discrete,   // A dedicated video card, i.e. NVIDIA RTX 3080.
    Integrated, // An integrated video card, i.e. AMD Radeon Graphics.
    Other,      // Other unknown device types (ie virtual video cards or other).
};

// IMPORTANT:
// Currently unsupported feature levels could be added later! I believe to start out its easier if we reduce the feature
// set we support (and focus on the most recent features). So no panic if the following seems overly restrictive.

enum class FeatureLevel : u8
{
    // Tiers lower than 12_0 are unsupported!
    Level_12_0,
    Level_12_1,
    Level_12_2,
};

enum class ResourceBindingTier : u8
{
    ResourceTier1,
    ResourceTier2,
    ResourceTier3,
};

enum class ShaderModel : u8
{
    SM_6_0,
    SM_6_1,
    SM_6_2,
    SM_6_3,
    SM_6_4,
    SM_6_5,
    // For bindless the ResourceDescriptorHeap is a must, this arrived in SM_6_6.
    SM_6_6,
    // VK 1.3 dynamic rendering requires SM_6_7.
    SM_6_7,
    SM_6_8,
    SM_6_9,
};

struct PhysicalDeviceInfo
{
    std::string deviceName;
    GPUDeviceType deviceType;
    double videoMemoryMB = 0;

    bool operator==(const PhysicalDeviceInfo& other) const
    {
        return other.deviceName == deviceName;
    }
};

class RHIPhysicalDevice : public RHIObject
{
public:
    RHIPhysicalDevice(const RHIPhysicalDevice&) = delete;
    RHIPhysicalDevice& operator=(const RHIPhysicalDevice&) = delete;
    RHIPhysicalDevice(RHIPhysicalDevice&&) = delete;
    RHIPhysicalDevice& operator=(RHIPhysicalDevice&&) = delete;

    // Criteria used to select the best device for the underlying RHI.
    bool operator>(const RHIPhysicalDevice& other) const;

#if !VEX_SHIPPING
    void DumpPhysicalDeviceInfo();
#endif

    bool IsFeatureSupported(Feature feature) const;
    bool HasCapability(Capability capability) const;
    FeatureLevel GetFeatureLevel() const;
    ResourceBindingTier GetResourceBindingTier() const;
    ShaderModel GetShaderModel() const;
    u32 GetMaxLocalConstantsByteSize() const;
    bool FormatSupportsLinearFiltering(TextureFormat format, bool isSRGB) const;
    GPUDeviceType GetDeviceType() const;

    bool SupportsMinimalRequirements() const;

    PhysicalDeviceInfo info;

protected:
    RHIPhysicalDevice() = default;
};

} // namespace vex