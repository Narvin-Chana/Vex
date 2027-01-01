#pragma once

#include <chrono>
#include <memory>
#include <mutex>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Synchronization.h>

#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>

namespace vex
{

struct UploadPage
{
    std::unique_ptr<RHIBuffer> buffer;
    u64 offset = 0;
};

struct UploadAllocation
{
    RHIBufferRange range;
    Span<byte> data;
};

class UploadPool
{
public:
    explicit UploadPool(RHI& rhi, u64 uploadPageByteSize, std::chrono::milliseconds uploadPageIdleTime);
    UploadPool(const UploadPool&) = delete;
    UploadPool& operator=(const UploadPool&) = delete;
    UploadPool(UploadPool&&) = delete;
    UploadPool& operator=(UploadPool&&) = delete;

    UploadPage AcquirePage(u64 minPageByteSize);
    void ReleasePages(std::vector<UploadPage> pages, SyncToken token);

    // Reclaims all currently expired pages.
    void ReclaimPages();

    [[nodiscard]] u64 GetPageByteSize() const
    {
        return uploadPageByteSize;
    }

private:
    NonNullPtr<RHI> rhi;
    std::mutex mutex;

    const u64 uploadPageByteSize;
    const std::chrono::milliseconds uploadPageIdleTime;

    struct FreePage
    {
        UploadPage page;
        std::chrono::steady_clock::time_point freedAt;
    };
    std::vector<FreePage> freePages;
    struct InFlightPage
    {
        UploadPage page;
        SyncToken inFlightUntil;
    };
    std::vector<InFlightPage> inFlightPages;
};

// Arena-type upload allocator. Allocations cannot be freed.
class UploadAllocator
{
public:
    explicit UploadAllocator(UploadPool& pool);

    UploadAllocation Allocate(u64 byteSize, u64 alignment);
    void OnSubmit(const SyncToken& submitToken);

private:
    static UploadAllocation Suballocate(UploadPage& page, u64 byteSize, u64 alignment);
    static bool Fits(const UploadPage& page, u64 byteSize, u64 alignment);

    NonNullPtr<UploadPool> pool;
    std::vector<UploadPage> pages;
};

} // namespace vex