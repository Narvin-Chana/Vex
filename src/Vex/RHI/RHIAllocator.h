#pragma once

#include <vector>

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/MemoryAllocation.h>

namespace vex
{

// Provides simple CPU-side tracking logic for allocating memory ranges inside memory pages (default size of 256MB per
// page).
class RHIAllocatorBase
{
protected:
    explicit RHIAllocatorBase(u32 memoryTypeCount);

    Allocation Allocate(u64 size, u64 alignment, u32 memoryTypeIndex);
    void Free(const Allocation& allocation);

    // Will perform the actual API calls to allocate/deallocate pages.
    virtual void OnPageAllocated(PageHandle handle, u32 memoryTypeIndex) = 0;
    virtual void OnPageFreed(PageHandle handle, u32 memoryTypeIndex) = 0;

    std::vector<FreeList<MemoryPageInfo, PageHandle>> pageInfos;
};

} // namespace vex