#pragma once

#include <vector>

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/MemoryAllocation.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

// Provides simple CPU-side tracking logic for allocating memory ranges inside memory pages (default size of 256MB per
// page).
class RHIAllocator : public RHIObject
{
public:
    RHIAllocator(const RHIAllocator&) = delete;
    RHIAllocator& operator=(const RHIAllocator&) = delete;
    RHIAllocator(RHIAllocator&&) = delete;
    RHIAllocator& operator=(RHIAllocator&&) = delete;

    void FreeResource(const Allocation& allocation);

protected:
    explicit RHIAllocator(u32 memoryTypeCount);

    Allocation Allocate(u64 size, u64 alignment, u32 memoryTypeIndex);
    void Free(const Allocation& allocation);

    std::vector<FreeList<MemoryPageInfo, PageHandle>> pageInfos;

private:
    // Will perform the actual API calls to allocate/deallocate pages.
    void OnPageAllocated(PageHandle handle, u32 memoryTypeIndex);
    void OnPageFreed(PageHandle handle, u32 memoryTypeIndex);
};

} // namespace vex