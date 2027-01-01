#pragma once

#include <optional>
#include <unordered_map>

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Resource.h>
#include <Vex/Core/Texture.h>

#include <Vex/RHI/RHITexture.h>

#include <Vex/RHI/DX12/DX12DescriptorHeap.h>
#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

struct DX12GPUContext;

// Uses the underlying resource's format if set to DXGI_FORMAT_UNKNOWN (and if the texture's format is not TYPELESS).
DXGI_FORMAT TextureViewToDXGIFormat(const TextureDesc& desc, const TextureViewDesc& view);

class DX12Texture final : public RHITexture
{
public:
    DX12Texture(NonNullPtr<DX12GPUContext> ctx, RHIAllocator& allocator, const TextureDesc& desc);
    // Takes ownership of the passed in texture.
    DX12Texture(NonNullPtr<DX12GPUContext> ctx, std::string name, ComPtr<ID3D12Resource> rawTex);
    ~DX12Texture() override;

    ID3D12Resource* GetNativeTexture() const
    {
        return texture.Get();
    }

    CD3DX12_CPU_DESCRIPTOR_HANDLE GetOrCreateRTVDSVView(const TextureViewDesc& view);

    NonNullPtr<DX12GPUContext> ctx;
    ComPtr<ID3D12Resource> texture;

    struct CacheEntry
    {
        u32 heapSlot = ~0U;
        BindlessHandle bindlessHandle = GInvalidBindlessHandle;
    };

    std::unordered_map<TextureViewDesc, CacheEntry> viewCache;

    static constexpr u32 InitialViewCountPerRTVHeap = 2;
    static constexpr u32 InitialViewCountPerDSVHeap = 1;

    // CPU-only visible heaps are "free" to create.
    // Aka they are just CPU memory, requiring no GPU calls.
    std::optional<DX12DescriptorHeap<DX12HeapType::RTV>> rtvHeap;
    std::optional<DX12DescriptorHeap<DX12HeapType::DSV>> dsvHeap;

    FreeListAllocator32 rtvHeapAllocator;
    FreeListAllocator32 dsvHeapAllocator;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHITexture>
{
    using Type = dx12::DX12Texture;
};
