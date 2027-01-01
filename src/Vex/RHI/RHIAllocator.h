#pragma once

#include <Vex/Core/MemoryAllocation.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIObject.h>

namespace vex
{

// Creates and frees the native memory of the pages, the page allocator decides where each resource goes.
class RHIAllocator : public RHIObject
{
public:
    RHIAllocator(const RHIAllocator&) = delete;
    RHIAllocator& operator=(const RHIAllocator&) = delete;
    RHIAllocator(RHIAllocator&&) = delete;
    RHIAllocator& operator=(RHIAllocator&&) = delete;

#pragma region API-Specific
    void FreeResource(const Allocation& allocation);
#pragma endregion

protected:
    RHIAllocator(u32 memoryTypeCount, u64 pageByteSize)
        : pageAllocator(memoryTypeCount, pageByteSize)
    {
    }

    PageAllocator pageAllocator;
};

} // namespace vex