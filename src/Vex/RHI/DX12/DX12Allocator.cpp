#include "DX12Allocator.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/DX12/DX12Debug.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>

namespace vex::dx12
{

namespace Allocator_Internal
{

static D3D12_HEAP_TYPE HeapTypeToDX12HeapType(HeapType heapType)
{
    switch (heapType)
    {
    case HeapType::GPUOnly:
        return D3D12_HEAP_TYPE_DEFAULT;
    case HeapType::CPURead:
        return D3D12_HEAP_TYPE_READBACK;
    case HeapType::CPUWrite:
        return D3D12_HEAP_TYPE_UPLOAD;
    default:
        VEX_LOG(Fatal, "Unsupported HeapType!");
    }
    std::unreachable();
}

} // namespace Allocator_Internal

DX12Allocator::DX12Allocator(NonNullPtr<DX12GPUContext> ctx)
    : RHIAllocator(magic_enum::enum_count<HeapType>(), ctx->settings->creation.allocatorPageSize)
    , ctx(ctx)
{
}

Allocation DX12Allocator::AllocateResource(ComPtr<ID3D12Resource>& resource,
                                           const CD3DX12_RESOURCE_DESC1& resourceDesc,
                                           HeapType heapType,
                                           u64 forcedAlignment,
                                           D3D12_BARRIER_LAYOUT initialLayout,
                                           const std::optional<D3D12_CLEAR_VALUE>& optionalClearValue)
{
    if (!ctx->settings->creation.useCustomResourceAllocator)
    {
        const CD3DX12_HEAP_PROPERTIES heapProps{ Allocator_Internal::HeapTypeToDX12HeapType(heapType) };
        chk << ctx->device->CreateCommittedResource3(&heapProps,
                                                     D3D12_HEAP_FLAG_NONE,
                                                     &resourceDesc,
                                                     initialLayout,
                                                     optionalClearValue.has_value() ? &optionalClearValue.value()
                                                                                    : nullptr,
                                                     nullptr,
                                                     0,
                                                     nullptr,
                                                     IID_PPV_ARGS(&resource));
        return {};
    }

    // Query device for the byte size and alignment of the resource.
    // We cannot compute this ourselves as this depends on hardware/vendors.
    D3D12_RESOURCE_ALLOCATION_INFO allocInfo =
        ctx->device->GetResourceAllocationInfo3(0, 1, &resourceDesc, nullptr, nullptr, nullptr);

    // If the caller has requested a forced alignment, take this into account.
    if (forcedAlignment != 0)
    {
        allocInfo.Alignment = std::max(allocInfo.Alignment, forcedAlignment);
    }

    // Allocates and handles finding an optimal place to allocate the memory.
    // No api calls will be made if a valid MemoryRange is already available, making this super fast!
    const auto [allocation, isNewPage] =
        pageAllocator.Allocate(allocInfo.SizeInBytes, allocInfo.Alignment, std::to_underlying(heapType));
    if (isNewPage)
    {
        CreatePage(allocation);
    }

#define VEX_DX12_ALLOCATOR_DEBUG_OVERLAPS 0
#define VEX_DX12_ALLOCATOR_DEBUG_ALLOCATIONS 0
#if (VEX_DX12_ALLOCATOR_DEBUG_ALLOCATIONS || VEX_DX12_ALLOCATOR_DEBUG_OVERLAPS)
    // Logs every allocation & detect overlaps (requires disabling the Freeing of resources).
    VEX_LOG(Info,
            "ALLOC: Size={}, Align={}, Offset=0x{:x}, Page={}, HeapType={}\n",
            allocInfo.SizeInBytes,
            allocInfo.Alignment,
            allocation.memoryRange.offset,
            allocation.pageHandle.GetIndex(),
            magic_enum::enum_name(heapType));
#endif

#if VEX_DX12_ALLOCATOR_DEBUG_OVERLAPS
    // Check for overlaps
    static std::array<std::vector<std::vector<std::pair<u64, u64>>>, 3>
        allocatedRanges; // offset, size pairs per page per heap
    u64 newStart = allocation.memoryRange.offset;
    u64 newEnd = newStart + allocation.memoryRange.size;
    allocatedRanges[std::to_underlying(heapType)].resize(allocation.pageHandle.GetIndex() + 1);

    for (auto [existingStart, existingSize] :
         allocatedRanges[std::to_underlying(heapType)][allocation.pageHandle.GetIndex()])
    {
        u64 existingEnd = existingStart + existingSize;
        if (!(newEnd <= existingStart || newStart >= existingEnd))
        {
            VEX_LOG(Fatal,
                    "OVERLAP DETECTED! New[0x{:x}-0x{:x}] vs Existing[0x{:x}-0x{:x}]\n",
                    newStart,
                    newEnd,
                    existingStart,
                    existingEnd);
        }
    }

    allocatedRanges[std::to_underlying(heapType)][allocation.pageHandle.GetIndex()].emplace_back(
        newStart,
        allocation.memoryRange.size);
#endif

    auto& heapList = heaps[std::to_underlying(heapType)];

    chk << ctx->device->CreatePlacedResource2(heapList[allocation.pageHandle].Get(),
                                              allocation.memoryRange.offset,
                                              &resourceDesc,
                                              initialLayout,
                                              optionalClearValue.has_value() ? &optionalClearValue.value() : nullptr,
                                              0,
                                              nullptr,
                                              IID_PPV_ARGS(&resource));

    return allocation;
}

void DX12Allocator::CreatePage(const Allocation& allocation)
{
    const HeapType heapType = static_cast<HeapType>(allocation.memoryTypeIndex);
    ComPtr<ID3D12Heap>& heap = heaps[allocation.memoryTypeIndex][allocation.pageHandle];
    u64 pageByteSize = pageAllocator.GetPageByteSize(allocation);

    // Using D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT will default to 64KB, which is valid for all resources APART
    // from MSAA textures.
    u64 heapAlignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    D3D12_HEAP_FLAGS heapFlags = D3D12_HEAP_FLAG_CREATE_NOT_ZEROED | D3D12_HEAP_FLAG_ALLOW_ALL_BUFFERS_AND_TEXTURES;

    const CD3DX12_HEAP_DESC heapDesc(pageByteSize,
                                     Allocator_Internal::HeapTypeToDX12HeapType(heapType),
                                     heapAlignment,
                                     heapFlags);

    chk << ctx->device->CreateHeap(&heapDesc, IID_PPV_ARGS(&heap));
    SetDebugName(*ctx, heap.Get(), std::format("AllocatorHeap: {}", magic_enum::enum_name(heapType)));
}

} // namespace vex::dx12

namespace vex
{

void RHIAllocator::FreeResource(const Allocation& allocation)
{
#if VEX_DX12_ALLOCATOR_DEBUG_OVERLAPS
    // Overlap debug requires leaking all resources.
    return;
#endif

    // Committed resources own their memory.
    if (allocation.pageHandle == GInvalidPageHandle)
    {
        return;
    }

    // Frees the underlying range, no api calls will be made if no page needs destroying, making this super fast!
    if (pageAllocator.Free(allocation))
    {
        // A page is only freed when a resource is freed and its the last occupying the page. Since resource clearing is
        // handled by deferred destruction, we can be certain that immediately deleting the heap is safe.
        Impl().heaps[allocation.memoryTypeIndex].erase(allocation.pageHandle);
    }
}

} // namespace vex
