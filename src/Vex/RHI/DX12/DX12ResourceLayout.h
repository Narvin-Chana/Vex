#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIResourceLayout.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

class DX12ResourceLayout final : public RHIResourceLayoutBase
{
public:
    explicit DX12ResourceLayout(NonNullPtr<DX12GPUContext> ctx);
    ~DX12ResourceLayout();

    DX12ResourceLayout(DX12ResourceLayout&&) = default;
    DX12ResourceLayout& operator=(DX12ResourceLayout&&) = default;

    const ComPtr<ID3D12RootSignature>& GetRootSignature() const;

protected:
    virtual void Cleanup(std::vector<RHIDeferredRelease>& deferredReleases) override;
    virtual void Compile() override;

    NonNullPtr<DX12GPUContext> ctx;
    ComPtr<ID3D12RootSignature> rootSignature;
};

} // namespace vex::dx12