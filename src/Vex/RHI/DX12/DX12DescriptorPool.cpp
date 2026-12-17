#include "DX12DescriptorPool.h"

#include <Vex/RHI/DX12/DX12Sampler.h>

namespace vex::dx12
{

DX12DescriptorPool::DX12DescriptorPool(NonNullPtr<DX12GPUContext> ctx)
    // TODO(https://trello.com/c/uGignSlW): allow resizing of the GPU heap, currently disallowed due to synchro issues.
    // The sampler heap however cannot be larger than GMaxBindlessSamplerCount.
    : ctx{ ctx }
    , gpuHeap(ctx, GDefaultDescriptorPoolSize, "ResourceDescriptorHeap")
    , samplerHeap(ctx, GMaxBindlessSamplerCount, "SamplerDescriptorHeap")
    , nullHeap(ctx, 1, "NullResourceDescriptorHeap")
    , samplerNullHeap(ctx, 1, "NullSamplerDescriptorHeap")
{
    samplerAllocator = {
        .generations = std::vector<u8>(GMaxBindlessSamplerCount),
        .handles = FreeListAllocator(GMaxBindlessSamplerCount),
    };
    // Fill in the null heap with a null SRV.
    static constexpr D3D12_SHADER_RESOURCE_VIEW_DESC NullDesc = {
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM,
        .ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
        .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
        .Texture2D =
        {
            .MipLevels = 1,
        },
    };
    ctx->device->CreateShaderResourceView(nullptr, &NullDesc, GetNullResourceDescriptor());

    static constexpr D3D12_SAMPLER_DESC NullSamplerDesc = {
        .Filter = D3D12_FILTER_MIN_MAG_MIP_POINT,
        .AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
        .AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
        .AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP,
    };
    ctx->device->CreateSampler(&NullSamplerDesc, GetNullSamplerDescriptor());
}

void DX12DescriptorPool::CopyDescriptor(BindlessHandle handle, CD3DX12_CPU_DESCRIPTOR_HANDLE descriptor)
{
    VEX_ASSERT(IsValid(DescriptorType::Resource, handle), "Invalid handle passed to DX12 Descriptor Pool.");
    ctx->device->CopyDescriptorsSimple(1, GetCPUDescriptor(handle), descriptor, D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
}

CD3DX12_CPU_DESCRIPTOR_HANDLE DX12DescriptorPool::GetCPUDescriptor(BindlessHandle handle)
{
    VEX_ASSERT(IsValid(DescriptorType::Resource, handle), "Invalid handle passed to DX12 Descriptor Pool.");
    return gpuHeap.GetCPUDescriptorHandle(handle.GetIndex());
}

CD3DX12_CPU_DESCRIPTOR_HANDLE DX12DescriptorPool::GetNullResourceDescriptor()
{
    return nullHeap.GetCPUDescriptorHandle(0);
}

CD3DX12_CPU_DESCRIPTOR_HANDLE DX12DescriptorPool::GetNullSamplerDescriptor()
{
    return samplerNullHeap.GetCPUDescriptorHandle(0);
}

CD3DX12_GPU_DESCRIPTOR_HANDLE DX12DescriptorPool::GetGPUDescriptor(BindlessHandle handle) const
{
    VEX_ASSERT(IsValid(DescriptorType::Resource, handle), "Invalid handle passed to DX12 Descriptor Pool.");
    return gpuHeap.GetGPUDescriptorHandle(handle.GetIndex());
}

} // namespace vex::dx12

namespace vex
{

void RHIDescriptorPool::CopyNullDescriptor(DescriptorType descriptorType, u32 slotIndex)
{
    auto& ctx = Impl().ctx;
    auto& gpuHeap = Impl().gpuHeap;
    auto& samplerHeap = Impl().samplerHeap;
    if (descriptorType == DescriptorType::Resource)
    {
        ctx->device->CopyDescriptorsSimple(1,
                                           gpuHeap.GetCPUDescriptorHandle(slotIndex),
                                           Impl().GetNullResourceDescriptor(),
                                           D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    }
    else // if (descriptorType == DescriptorType::Sampler)
    {
        ctx->device->CopyDescriptorsSimple(1,
                                           samplerHeap.GetCPUDescriptorHandle(slotIndex),
                                           Impl().GetNullSamplerDescriptor(),
                                           D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER);
    }
}

BindlessHandle RHIDescriptorPool::CreateBindlessSampler(const BindlessTextureSampler& textureSampler)
{
    auto& ctx = Impl().ctx;
    auto& samplerHeap = Impl().samplerHeap;
    const BindlessHandle bindlessHandle = AllocateStaticDescriptor(DescriptorType::Sampler);
    const D3D12_SAMPLER_DESC samplerDesc =
        dx12::GraphicsPipeline::GetDX12SamplerDescFromBindlessTextureSampler(textureSampler);
    ctx->device->CreateSampler(&samplerDesc, samplerHeap.GetCPUDescriptorHandle(bindlessHandle.GetIndex()));
    return bindlessHandle;
}

void RHIDescriptorPool::FreeBindlessSampler(BindlessHandle handle)
{
    FreeStaticDescriptor(DescriptorType::Sampler, handle);
}

} // namespace vex
