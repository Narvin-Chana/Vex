#include "DX12PhysicalDevice.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/Formattable.h>
#include <Vex/Core/Utility/WString.h>

#include <Vex/RHI/DX12/DX12Formats.h>

namespace vex::dx12
{

constexpr D3D_SHADER_MODEL GMinimumShaderModel = D3D_SHADER_MODEL_6_6;
constexpr D3D12_RAYTRACING_TIER GMinimumRayTracingTier = D3D12_RAYTRACING_TIER_1_0;
constexpr D3D12_MESH_SHADER_TIER GMinimumMeshShaderTier = D3D12_MESH_SHADER_TIER_1;
constexpr D3D_FEATURE_LEVEL GMinimumFeatureLevel = D3D_FEATURE_LEVEL_12_1;

DX12PhysicalDevice::DX12PhysicalDevice(ComPtr<IDXGIAdapter4> adapter, const ComPtr<DX12Device>& device)
    : adapter(std::move(adapter))
    , device{ device }
{
    chk << this->adapter->GetDesc3(&desc);

    info.deviceName = PlatformUtil::WStringToString(desc.Description);
    info.videoMemoryMB = static_cast<double>(desc.DedicatedVideoMemory) / (1024.0 * 1024.0);
    info.deviceType = GetDeviceType();
    chk << featureSupport.Init(device.Get());
}

bool DX12PhysicalDevice::SupportsTightAlignment() const
{
    return featureSupport.TightAlignmentSupportTier() > D3D12_TIGHT_ALIGNMENT_TIER_NOT_SUPPORTED;
}

bool DX12PhysicalDevice::SupportsIndependentFrontAndBackStencilRef() const
{
    return featureSupport.IndependentFrontAndBackStencilRefMaskSupported();
}

bool DX12PhysicalDevice::SupportsAlphaBlendFactor() const
{
    return featureSupport.AlphaBlendFactorSupported();
}

FeatureLevel DX12PhysicalDevice::ConvertDX12FeatureLevelToFeatureLevel(D3D_FEATURE_LEVEL featureLevel)
{
    switch (featureLevel)
    {
    case D3D_FEATURE_LEVEL_12_0:
        return FeatureLevel::Level_12_0;
    case D3D_FEATURE_LEVEL_12_1:
        return FeatureLevel::Level_12_1;
    case D3D_FEATURE_LEVEL_12_2:
        return FeatureLevel::Level_12_2;
    default:
        // Can't use magic_enum because D3D_FEATURE_LEVEL_x_x are VEEEERY high numbers and surpasses magic_enum's
        // limits...
        VEX_LOG(Fatal, "Unsupported DX12 feature level.");
    }
    std::unreachable();
}

D3D_FEATURE_LEVEL DX12PhysicalDevice::ConvertFeatureLevelToDX12FeatureLevel(FeatureLevel featureLevel)
{
    switch (featureLevel)
    {
    case FeatureLevel::Level_12_0:
        return D3D_FEATURE_LEVEL_12_0;
    case FeatureLevel::Level_12_1:
        return D3D_FEATURE_LEVEL_12_1;
    case FeatureLevel::Level_12_2:
        return D3D_FEATURE_LEVEL_12_2;
    default:
        VEX_LOG(Fatal, "Unsupported feature level: {}.", featureLevel);
    }
    std::unreachable();
}

ResourceBindingTier DX12PhysicalDevice::ConvertDX12ResourceBindingTierToResourceBindingTier(
    D3D12_RESOURCE_BINDING_TIER resourceBindingTier)
{
    switch (resourceBindingTier)
    {
    case D3D12_RESOURCE_BINDING_TIER_3:
        return ResourceBindingTier::ResourceTier3;
    default:
        VEX_LOG(Fatal, "Unsupported DX12 resource binding tier: {}.", magic_enum::enum_name(resourceBindingTier));
    }
    std::unreachable();
}

ShaderModel DX12PhysicalDevice::ConvertDX12ShaderModelToShaderModel(D3D_SHADER_MODEL shaderModel)
{
    using enum ShaderModel;
    switch (shaderModel)
    {
    case D3D_SHADER_MODEL_6_0:
        return SM_6_0;
    case D3D_SHADER_MODEL_6_1:
        return SM_6_1;
    case D3D_SHADER_MODEL_6_2:
        return SM_6_2;
    case D3D_SHADER_MODEL_6_3:
        return SM_6_3;
    case D3D_SHADER_MODEL_6_4:
        return SM_6_4;
    case D3D_SHADER_MODEL_6_5:
        return SM_6_5;
    case D3D_SHADER_MODEL_6_6:
        return SM_6_6;
    case D3D_SHADER_MODEL_6_7:
        return SM_6_7;
    case D3D_SHADER_MODEL_6_8:
        return SM_6_8;
    case D3D_SHADER_MODEL_6_9:
        return SM_6_9;
    case D3D_SHADER_MODEL_6_10:
        return SM_6_10;
    default:
        VEX_LOG(Fatal, "Unsupported shader model: {}.", magic_enum::enum_name(shaderModel));
    }
    std::unreachable();
}

} // namespace vex::dx12

namespace vex
{

bool RHIPhysicalDevice::IsFeatureSupported(Feature feature) const
{
    const auto& self = Impl();
    switch (feature)
    {
    case Feature::MeshShader:
        // Check mesh shader support through options7
        return self.featureSupport.MeshShaderTier() >= dx12::GMinimumMeshShaderTier;
    case Feature::RayTracing:
    {
        bool rayTracingSupported = self.featureSupport.RaytracingTier() >= dx12::GMinimumRayTracingTier;
        // For correctness, RT also requires SM_6_3+, although Vex itself requires 6_6.
        rayTracingSupported &= self.featureSupport.HighestShaderModel() >= D3D_SHADER_MODEL_6_3;
        return rayTracingSupported;
    }
    case Feature::DepthBounds:
        return self.featureSupport.DepthBoundsTestSupported();
    case Feature::LogicOp:
        return self.featureSupport.OutputMergerLogicOp();
    case Feature::AlphaBlendFactor:
        return self.SupportsAlphaBlendFactor();
    case Feature::IndependentFrontAndBackStencilRef:
        return self.SupportsIndependentFrontAndBackStencilRef();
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
        // DX12 has no built-in way to generate mip-maps.
        return false;
    case Capability::PresentResetsBackBufferToUndefined:
        // DXGI and Enhanced Barriers guarantee that calling Present does not affect the backBuffer's state.
        return false;
    case Capability::LogicOpWithIndependentColorWriteMasks:
        // DX12 logic operations disable independent blending, so every render target uses the first one's mask.
        return false;
    default:
        VEX_LOG(Fatal, "Unable to determine capbility support for {}", capability);
        return false;
    }
}

FeatureLevel RHIPhysicalDevice::GetFeatureLevel() const
{
    const auto& self = Impl();
    return dx12::DX12PhysicalDevice::ConvertDX12FeatureLevelToFeatureLevel(
        self.featureSupport.MaxSupportedFeatureLevel());
}

ResourceBindingTier RHIPhysicalDevice::GetResourceBindingTier() const
{
    const auto& self = Impl();
    return dx12::DX12PhysicalDevice::ConvertDX12ResourceBindingTierToResourceBindingTier(
        self.featureSupport.ResourceBindingTier());
}

ShaderModel RHIPhysicalDevice::GetShaderModel() const
{
    const auto& self = Impl();
    // CD3DX12FeatureSupport does not query SM_6_10 yet.
    D3D12_FEATURE_DATA_SHADER_MODEL shaderModel{ D3D_SHADER_MODEL_6_10 };
    chk << self.device->CheckFeatureSupport1(D3D12_FEATURE_SHADER_MODEL,
                                             &shaderModel,
                                             sizeof(shaderModel),
                                             D3D12_SDK_VERSION);
    return dx12::DX12PhysicalDevice::ConvertDX12ShaderModelToShaderModel(shaderModel.HighestShaderModel);
}

u32 RHIPhysicalDevice::GetMaxLocalConstantsByteSize() const
{
    // 64 DWORDS is the hard-coded DX12 limit for root signatures.
    return 64 * sizeof(DWORD);
}

u64 RHIPhysicalDevice::GetMinStorageBufferOffsetAlignment() const
{
    // DX12 expresses offsets in elements, there is no additional alignment to respect.
    return 1;
}

bool RHIPhysicalDevice::FormatSupportsLinearFiltering(TextureFormat format, bool isSRGB) const
{
    const auto& self = Impl();
    D3D12_FEATURE_DATA_FORMAT_SUPPORT formatSupport{ .Format = dx12::TextureFormatToDXGI(format, isSRGB) };
    chk << self.device->CheckFeatureSupport1(D3D12_FEATURE_FORMAT_SUPPORT,
                                             &formatSupport,
                                             sizeof(formatSupport),
                                             D3D12_SDK_VERSION);

    const bool supportsLinearFiltering = (formatSupport.Support1 & D3D12_FORMAT_SUPPORT1_SHADER_SAMPLE) != 0;
    return supportsLinearFiltering;
}

GPUDeviceType RHIPhysicalDevice::GetDeviceType() const
{
    const auto& self = Impl();
    D3D12_FEATURE_DATA_ARCHITECTURE arch{};
    chk << self.device->CheckFeatureSupport1(D3D12_FEATURE_ARCHITECTURE, &arch, sizeof(arch), D3D12_SDK_VERSION);
    return arch.UMA ? GPUDeviceType::Integrated : GPUDeviceType::Discrete;
}

bool RHIPhysicalDevice::SupportsMinimalRequirements() const
{
    const auto& self = Impl();
    // Vex requires a minimum feature level of 12_1.
    if (self.featureSupport.MaxSupportedFeatureLevel() < dx12::GMinimumFeatureLevel)
    {
        return false;
    }

    // Vex requires DX12's EnhancedBarriers for GPU resource synchronization.
    if (!self.featureSupport.EnhancedBarriersSupported())
    {
        return false;
    }

    // Vex requires functional render passes, only outdated D3D12 runtimes do not have them.
    if (!self.featureSupport.RenderPassesValid())
    {
        return false;
    }

    // Vex requires async commands for texture clears, either supported by the driver or emulated by the D3D12 runtime.
    D3D12_FEATURE_DATA_ASYNC_COMMANDS asyncCommands{};
    if (FAILED(self.device->CheckFeatureSupport1(D3D12_FEATURE_ASYNC_COMMANDS,
                                                 &asyncCommands,
                                                 sizeof(asyncCommands),
                                                 D3D12_SDK_VERSION)) ||
        asyncCommands.Impl == D3D12_ASYNC_COMMANDS_IMPL_NOT_SUPPORTED)
    {
        return false;
    }

    // Vex requires SM6_6 for bindless (currently a hard requirement due to Vex not supporting "bindful" code).
    if (self.featureSupport.HighestShaderModel() < dx12::GMinimumShaderModel)
    {
        return false;
    }

    return true;
}

} // namespace vex
