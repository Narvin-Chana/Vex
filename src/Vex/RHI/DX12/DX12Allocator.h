#pragma once

#include <unordered_map>

#include <Vex/Core/Resource.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIAllocator.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

using HeapType = ResourceMemoryLocality;

class DX12Allocator final : public RHIAllocator
{
public:
    explicit DX12Allocator(NonNullPtr<DX12GPUContext> ctx);

    Allocation AllocateResource(ComPtr<ID3D12Resource>& resource,
                                const CD3DX12_RESOURCE_DESC1& resourceDesc,
                                HeapType heapType,
                                u64 forcedAlignment = 0,
                                D3D12_BARRIER_LAYOUT initialLayout = D3D12_BARRIER_LAYOUT_UNDEFINED,
                                const std::optional<D3D12_CLEAR_VALUE>& optionalClearValue = std::nullopt);

    void CreatePage(const Allocation& allocation);

    NonNullPtr<DX12GPUContext> ctx;

    // Contains all API-specific data for a specific freeList handle.
    std::array<std::unordered_map<PageHandle, ComPtr<ID3D12Heap>>, magic_enum::enum_count<HeapType>()> heaps;

    // TODO: Add support for GPU_UPLOAD heap for ultra-fast upload using ReBar. Requires device querying to determine
    // rebar size.
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIAllocator>
{
    using Type = dx12::DX12Allocator;
};
