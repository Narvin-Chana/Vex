#pragma once

#include <optional>
#include <vector>

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Handle.h>

#if defined(_WIN32)
#ifdef GetFreeSpace
#undef GetFreeSpace
#endif
#endif

namespace vex
{
struct MemoryRange
{
    u64 offset;
    u64 size;

    constexpr bool operator==(const MemoryRange&) const = default;

    // When sorting only the offsets have importance.
    constexpr auto operator<=>(const MemoryRange& other) const
    {
        return offset <=> other.offset;
    }

    constexpr u64 end() const
    {
        return offset + size;
    }
};

struct MemoryPageInfo
{
    // Vex allocates pages of a default size of 256MB.
    static constexpr u64 DefaultPageByteSize = 256 * 1024 * 1024;

    MemoryPageInfo(u32 memoryTypeIndex, u64 pageByteSize = DefaultPageByteSize);

    std::optional<MemoryRange> Allocate(u64 size, u64 alignment);
    void Free(const MemoryRange& range);

    [[nodiscard]] u64 GetByteSize() const
    {
        return pageByteSize;
    }

    [[nodiscard]] u64 GetFreeSpace() const
    {
        u64 totalAllocated = 0;
        for (const auto& range : allocatedRanges)
        {
            totalAllocated += range.size;
        }
        return pageByteSize - totalAllocated;
    }

private:
    // Searches for the first range that contains enough space to fit the requested data and, if found, returns the
    // memory range.
    std::optional<MemoryRange> FindFreeSpace(u64 size, u64 alignment) const;

    u32 memoryTypeIndex;
    u64 pageByteSize;
    std::vector<MemoryRange> allocatedRanges;
};

struct PageHandle : Handle64<PageHandle>
{
};

inline constexpr PageHandle GInvalidPageHandle{};

struct Allocation
{
    u32 memoryTypeIndex = 0;
    PageHandle pageHandle = GInvalidPageHandle;
    MemoryRange memoryRange = {};
};

// Provides simple CPU-side tracking logic for allocating memory ranges inside memory pages (default size of 256MB per
// page). The caller owns the native memory of each page.
class PageAllocator
{
public:
    struct Result
    {
        Allocation allocation;
        // The native memory of the page has to be created before using the allocation.
        bool isNewPage = false;
    };

    explicit PageAllocator(u32 memoryTypeCount);

    [[nodiscard]] Result Allocate(u64 size, u64 alignment, u32 memoryTypeIndex);
    // Returns true if the page was removed, its native memory then has to be freed.
    [[nodiscard]] bool Free(const Allocation& allocation);

    [[nodiscard]] u64 GetPageByteSize(const Allocation& allocation) const;

private:
    std::vector<FreeList<MemoryPageInfo, PageHandle>> pageInfos;
};

} // namespace vex