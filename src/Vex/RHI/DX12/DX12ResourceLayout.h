#pragma once

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIResourceLayout.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex
{
struct StaticTextureSampler;
} // namespace vex

namespace vex::dx12
{
struct DX12GPUContext;

class DX12ResourceLayout final : public RHIResourceLayout
{
public:
    DX12ResourceLayout(NonNullPtr<DX12GPUContext> ctx, Span<const StaticTextureSampler> staticSamplers);
    ~DX12ResourceLayout() override;

    const ComPtr<ID3D12RootSignature>& GetRootSignature() const;

    NonNullPtr<DX12GPUContext> ctx;
    ComPtr<ID3D12RootSignature> rootSignature;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIResourceLayout>
{
    using Type = dx12::DX12ResourceLayout;
};
