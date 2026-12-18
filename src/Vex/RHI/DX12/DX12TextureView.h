#pragma once

#include <optional>

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHITextureView.h>

#include <Vex/RHI/DX12/DX12DescriptorHeap.h>
#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

struct DX12GPUContext;
class DX12Texture;

class DX12TextureView final : public RHITextureView
{
public:
    DX12TextureView(NonNullPtr<DX12GPUContext> ctx, DX12Texture& texture, const TextureViewDesc& desc);

    // Only valid for render target and depth stencil views.
    CD3DX12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptor();

private:
    // CPU-only heaps are plain CPU memory, so one per view costs no GPU work.
    std::optional<DX12DescriptorHeap<DX12HeapType::RTV>> rtvHeap;
    std::optional<DX12DescriptorHeap<DX12HeapType::DSV>> dsvHeap;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHITextureView>
{
    using Type = dx12::DX12TextureView;
};
