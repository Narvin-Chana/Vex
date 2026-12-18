#include "DX12Allocator.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Core/Utility/WString.h>

#include <Vex/RHI/DX12/DX12GPUContext.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>

namespace vex::dx12
{

DX12Allocator::DX12Allocator(NonNullPtr<DX12GPUContext> ctx)
    : RHIAllocator(magic_enum::enum_count<HeapType>())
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
    Allocation allocation = Allocate(allocInfo.SizeInBytes, allocInfo.Alignment, std::to_underlying(heapType));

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

} // namespace vex::dx12

namespace vex
{

void RHIAllocator::FreeResource(const Allocation& allocation)
{
#if VEX_DX12_ALLOCATOR_DEBUG_OVERLAPS
    // Overlap debug requires leaking all resources.
    return;
#endif

    // Frees the underlying range, no api calls will be made if no page needs destroying, making this super fast!
    Free(allocation);
}

void RHIAllocator::OnPageAllocated(PageHandle pageHandle, u32 heapIndex)
{
    auto& self = Impl();
    auto& heapList = self.heaps[heapIndex];
    u64 pageByteSize = pageInfos[heapIndex][pageHandle].GetByteSize();

    // Using D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT will default to 64KB, which is valid for all resources APART
    // from MSAA textures.
    u64 heapAlignment = D3D12_DEFAULT_RESOURCE_PLACEMENT_ALIGNMENT;
    D3D12_HEAP_FLAGS heapFlags = D3D12_HEAP_FLAG_CREATE_NOT_ZEROED | D3D12_HEAP_FLAG_ALLOW_ALL_BUFFERS_AND_TEXTURES;

    CD3DX12_HEAP_DESC heapDesc;
    switch (static_cast<dx12::HeapType>(heapIndex))
    {
    case dx12::HeapType::GPUOnly:
        heapDesc = CD3DX12_HEAP_DESC(pageByteSize, D3D12_HEAP_TYPE_DEFAULT, heapAlignment, heapFlags);
        break;
    case dx12::HeapType::CPURead:
        heapDesc = CD3DX12_HEAP_DESC(pageByteSize, D3D12_HEAP_TYPE_READBACK, heapAlignment, heapFlags);
        break;
    case dx12::HeapType::CPUWrite:
        heapDesc = CD3DX12_HEAP_DESC(pageByteSize, D3D12_HEAP_TYPE_UPLOAD, heapAlignment, heapFlags);
        break;
    default:
        VEX_LOG(Fatal, "Unsupported dx12::HeapType!");
    }

    chk << self.ctx->device->CreateHeap(&heapDesc, IID_PPV_ARGS(&heapList[pageHandle]));
    if (self.ctx->settings->creation.enableNamedGPUResources)
    {
        chk << heapList[pageHandle]->SetName(
            PlatformUtil::StringToWString(
                std::format("AllocatorHeap: {}", magic_enum::enum_name(static_cast<dx12::HeapType>(heapIndex))))
                .c_str());
    }
}

void RHIAllocator::OnPageFreed(PageHandle pageHandle, u32 heapIndex)
{
    auto& self = Impl();
    // A page is only freed when a resource is freed and its the last occupying the page. Since resource clearing is
    // handled by deferred destruction, we can be certain that immediately deleting the heap is safe.
    self.heaps[heapIndex].erase(pageHandle);
}

} // namespace vex
