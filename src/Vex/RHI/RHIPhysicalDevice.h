#pragma once

#include <Vex/Core/Formats.h>
#include <Vex/Core/PhysicalDevice.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIObject.h>

namespace vex
{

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

    PhysicalDeviceInfo info;

#pragma region API-Specific
    static bool HasCapability(Capability capability);
    bool IsFeatureSupported(Feature feature) const;
    FeatureLevel GetFeatureLevel() const;
    ResourceBindingTier GetResourceBindingTier() const;
    ShaderModel GetShaderModel() const;
    u32 GetMaxLocalConstantsByteSize() const;
    u64 GetMinStorageBufferOffsetAlignment() const;
    bool FormatSupportsLinearFiltering(TextureFormat format, bool isSRGB) const;
    GPUDeviceType GetDeviceType() const;

    bool SupportsMinimalRequirements() const;
#pragma endregion

protected:
    RHIPhysicalDevice() = default;
};

} // namespace vex