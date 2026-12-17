#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIDescriptorPool.h>

#include <Vex/RHI/DX12/DX12DescriptorHeap.h>
#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

class DX12DescriptorPool final : public RHIDescriptorPoolBase
{
public:
    explicit DX12DescriptorPool(NonNullPtr<DX12GPUContext> ctx);

    virtual BindlessHandle CreateBindlessSampler(const BindlessTextureSampler& textureSampler) override;
    virtual void FreeBindlessSampler(BindlessHandle handle) override;

    virtual void CopyNullDescriptor(DescriptorType descriptorType, u32 slotIndex) override;

    void CopyDescriptor(BindlessHandle handle, CD3DX12_CPU_DESCRIPTOR_HANDLE descriptor);
    CD3DX12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptor(BindlessHandle handle);
    CD3DX12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptor(BindlessHandle handle) const;

    ComPtr<ID3D12DescriptorHeap>& GetNativeDescriptorHeap()
    {
        return gpuHeap.GetNativeDescriptorHeap();
    }

    ComPtr<ID3D12DescriptorHeap>& GetNativeSamplerDescriptorHeap()
    {
        return samplerHeap.GetNativeDescriptorHeap();
    }

private:
    CD3DX12_CPU_DESCRIPTOR_HANDLE GetNullResourceDescriptor();
    CD3DX12_CPU_DESCRIPTOR_HANDLE GetNullSamplerDescriptor();

    NonNullPtr<DX12GPUContext> ctx;

    DX12DescriptorHeap<DX12HeapType::CBV_SRV_UAV, DX12HeapFlags::SHADER_VISIBLE> gpuHeap;
    DX12DescriptorHeap<DX12HeapType::SAMPLER, DX12HeapFlags::SHADER_VISIBLE> samplerHeap;

    // Used to store a single null descriptor, useful for avoiding invalid texture usage (and avoiding gpu hangs) if a
    // shader ever tries to access an invalid resource.
    DX12DescriptorHeap<DX12HeapType::CBV_SRV_UAV, DX12HeapFlags::NONE> nullHeap;
    DX12DescriptorHeap<DX12HeapType::SAMPLER, DX12HeapFlags::NONE> samplerNullHeap;

    friend class DX12CommandList;
};

} // namespace vex::dx12