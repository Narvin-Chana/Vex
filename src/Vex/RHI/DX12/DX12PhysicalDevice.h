#pragma once

#include <Vex/RHI/RHIPhysicalDevice.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

class DX12PhysicalDevice final : public RHIPhysicalDevice
{
public:
    DX12PhysicalDevice(ComPtr<IDXGIAdapter4> adapter, const ComPtr<ID3D12Device>& device);

    bool SupportsTightAlignment() const;
    bool SupportsIndependentFrontAndBackStencilRef() const;
    bool SupportsAlphaBlendFactor() const;

    static FeatureLevel ConvertDX12FeatureLevelToFeatureLevel(D3D_FEATURE_LEVEL featureLevel);
    static D3D_FEATURE_LEVEL ConvertFeatureLevelToDX12FeatureLevel(FeatureLevel featureLevel);
    static ResourceBindingTier ConvertDX12ResourceBindingTierToResourceBindingTier(
        D3D12_RESOURCE_BINDING_TIER resourceBindingTier);
    static ShaderModel ConvertDX12ShaderModelToShaderModel(D3D_SHADER_MODEL shaderModel);

    ComPtr<IDXGIAdapter4> adapter;
    ComPtr<ID3D12Device> device;

    // Cached feature support data (to avoid requerying the device).
    CD3DX12FeatureSupport featureSupport;

    DXGI_ADAPTER_DESC3 desc;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIPhysicalDevice>
{
    using Type = dx12::DX12PhysicalDevice;
};
