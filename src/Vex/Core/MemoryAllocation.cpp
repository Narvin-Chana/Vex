#include "MemoryAllocation.h"

#include <algorithm>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <VexMacros.h>

namespace vex
{

MemoryPageInfo::MemoryPageInfo(u32 memoryTypeIndex, u64 pageByteSize)
    : memoryTypeIndex(memoryTypeIndex)
    , pageByteSize(pageByteSize)
{
}

std::optional<MemoryRange> MemoryPageInfo::Allocate(u64 size, u64 alignment)
{
    auto range = FindFreeSpace(size, alignment);
    if (!range.has_value())
    {
        return std::nullopt;
    }
    allocatedRanges.emplace_back(range.value());

    // Keep allocated ranges sorted for easier traversal.
    std::ranges::sort(allocatedRanges, std::less<MemoryRange>{});

    return range.value();
}

void MemoryPageInfo::Free(const MemoryRange& range)
{
#if defined(__clang__) && defined(_MSC_VER)
    // clang-cl with MSVC STL has a bug where std::find will attempt to use SIMD vectorization even when the underlying
    // T is not vectorizable (in this case due to MemoryRange being too big). The stop-gap fix is to use std::find_if
    // instead.
    // NB:
    //  - std::erase    uses std::remove    which uses std::find
    //  - std::erase_if uses std::remove_if which uses std::find_if

    std::erase_if(allocatedRanges, [&range](const MemoryRange& r) { return r == range; });
#else
    std::erase(allocatedRanges, range);
#endif
}

// Searches for the first range that contains enough space to fit the requested data and, if found, returns the
// memory range.
std::optional<MemoryRange> MemoryPageInfo::FindFreeSpace(u64 size, u64 alignment) const
{
    u64 searchOffset = 0;

    // Check in between currently allocated ranges.
    for (auto& range : allocatedRanges)
    {
        u64 alignedOffset = ByteUtil::AlignUp(searchOffset, alignment);

        if (alignedOffset + size <= range.offset)
        {
            return MemoryRange{ .offset = alignedOffset, .size = size };
        }

        // Move to searchOffset the end of this range, and check the next one!
        searchOffset = range.end();
    }

    // Check after the last allocated range.
    u64 alignedOffset = ByteUtil::AlignUp(searchOffset, alignment);
    if (alignedOffset + size <= pageByteSize)
    {
        return MemoryRange{ .offset = alignedOffset, .size = size };
    }

    // No space found!
    return std::nullopt;
}

PageAllocator::PageAllocator(u32 memoryTypeCount, u64 defaultPageByteSize)
    : defaultPageByteSize(defaultPageByteSize)
    , pageInfos(memoryTypeCount)
{
}

PageAllocator::Result PageAllocator::Allocate(u64 size, u64 alignment, u32 memoryTypeIndex)
{
    u64 alignedSize = ByteUtil::AlignUp(size, alignment);

    auto& memoryPages = pageInfos[memoryTypeIndex];
    for (auto it = memoryPages.begin(); it != memoryPages.end(); ++it)
    {
        // If page is too small, skip it as there's no chance it will allow us to allocate.
        if (defaultPageByteSize == 0 || alignedSize > it->GetFreeSpace())
        {
            continue;
        }

        if (auto res = it->Allocate(size, alignment))
        {
#if !VEX_SHIPPING
            VEX_LOG(Verbose, "Allocated subresource: size {} offset {}", res.value().size, res.value().offset);
#endif

            return {
                .allocation = {
                    .memoryTypeIndex = memoryTypeIndex,
                    .pageHandle = it.GetHandle(),
                    .memoryRange = res.value(),
                },
                .isNewPage = false,
            };
        }
    }

    // No valid page was found, we have to create a new page.
    PageHandle pageHandle = memoryPages.AllocateElement(
        MemoryPageInfo(memoryTypeIndex, std::max(alignedSize, defaultPageByteSize)));
#if !VEX_SHIPPING
    VEX_LOG(Verbose,
            "Allocated new page: size {} alignment {}!",
            std::max(alignedSize, defaultPageByteSize),
            alignment);
#endif

    if (auto res = memoryPages[pageHandle].Allocate(size, alignment))
    {
#if !VEX_SHIPPING
        VEX_LOG(Verbose, "Allocated subresource: size {} offset {}", res.value().size, res.value().offset);
#endif
        return {
            .allocation = {
                .memoryTypeIndex = memoryTypeIndex,
                .pageHandle = pageHandle,
                .memoryRange = res.value(),
            },
            .isNewPage = true,
        };
    }

    VEX_LOG(Fatal,
            "The program was unable to fit the requested allocation in any existing pages AND was unable to "
            "allocate a new page for: size {} and alignment {} on memory type index: {}!",
            size,
            alignment,
            memoryTypeIndex);
    std::unreachable();
}

bool PageAllocator::Free(const Allocation& allocation)
{
    if (allocation.pageHandle == GInvalidPageHandle)
    {
        VEX_LOG(Fatal, "Invalid page handle was passed to PageAllocator::Free()");
    }

    auto& memoryPages = pageInfos[allocation.memoryTypeIndex];
    auto& page = memoryPages[allocation.pageHandle];
#if !VEX_SHIPPING
    VEX_LOG(Verbose,
            "Freed subresource: size {} offset {} type {}",
            allocation.memoryRange.size,
            allocation.memoryRange.offset,
            allocation.memoryTypeIndex);
#endif
    page.Free(allocation.memoryRange);

    // If the page is a non-default sized page and was completely freed up (this was the last resource inside the
    // page), we can delete it.
    if (page.GetByteSize() != defaultPageByteSize && page.GetFreeSpace() == page.GetByteSize())
    {
#if !VEX_SHIPPING
        VEX_LOG(Verbose, "Freed page: size {}", page.GetByteSize());
#endif

        memoryPages.FreeElement(allocation.pageHandle);
        return true;
    }

    // Default sized pages persist, even when empty, as they will be the place where most memory gets stored.
    // TBD if we want to have some tracking to also free those, right now its good enough to just keep expanding on
    // demand.
    return false;
}

u64 PageAllocator::GetPageByteSize(const Allocation& allocation) const
{
    return pageInfos[allocation.memoryTypeIndex][allocation.pageHandle].GetByteSize();
}

} // namespace vex