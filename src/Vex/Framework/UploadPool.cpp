#include "UploadPool.h"

#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHIPhysicalDevice.h>

namespace vex
{

UploadPool::UploadPool(RHI& rhi, u64 uploadPageByteSize, std::chrono::milliseconds uploadPageIdleTime)
    : rhi(rhi)
    , uploadPageByteSize(uploadPageByteSize)
    , uploadPageIdleTime(uploadPageIdleTime)
{
    VEX_CHECK(uploadPageByteSize > 0, "The upload pool's page size must be larger than 0.");
}

UploadPage UploadPool::AcquirePage(u64 minPageByteSize)
{
    if (minPageByteSize == uploadPageByteSize)
    {
        // Check if we have a free page to give.
        std::scoped_lock lock(mutex);
        if (!freePages.empty())
        {
            UploadPage page = std::move(freePages.back().page);
            freePages.pop_back();
            return page;
        }
    }

    // Allocate and return a new page.
    UploadPage newPage{
        .buffer = rhi->CreateBuffer(BufferDesc{
            // Short name to allow for SSO.
            .name = "UploadPage",
            .byteSize = minPageByteSize,
            // Vulkan requires build AS usage for BLAS/TLAS inputs.
            .usage = rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing)
                         ? BufferUsage::BuildAccelerationStructure
                         : BufferUsage::None,
            .memoryLocality = ResourceMemoryLocality::CPUWrite,
        }),
    };
    return newPage;
}

void UploadPool::ReleasePages(std::vector<UploadPage> pages, SyncToken token)
{
    std::scoped_lock lock(mutex);
    for (auto& page : pages)
    {
        page.offset = 0;
        inFlightPages.push_back(InFlightPage{
            .page = std::move(page),
            .inFlightUntil = token,
        });
    }
}

void UploadPool::ReclaimPages()
{
    const auto now = std::chrono::steady_clock::now();
    std::vector<UploadPage> pagesToDestroy;
    {
        std::scoped_lock lock(mutex);
        std::erase_if(inFlightPages,
                      [this, &now, &pagesToDestroy](auto& item)
                      {
                          auto& [page, inFlightUntil] = item;

                          // Is work using this page finished?
                          if (!rhi->IsTokenComplete(inFlightUntil))
                          {
                              return false;
                          }

                          // Is this a buffer we want to pool?
                          if (page.buffer->GetDesc().byteSize == uploadPageByteSize)
                          {
                              freePages.push_back(FreePage{ .page = std::move(page), .freedAt = now });
                          }
                          else
                          {
                              pagesToDestroy.push_back(std::move(page));
                          }
                          return true;
                      });

        // Also check and clear expired pages.
        // These are pages which were left idle/unused for too long, an idle time of 0 means pages never expire.
        if (uploadPageIdleTime > std::chrono::milliseconds::zero())
        {
            std::erase_if(freePages,
                          [this, &now, &pagesToDestroy](auto& item)
                          {
                              auto& [page, freedAt] = item;
                              if (now - freedAt >= uploadPageIdleTime)
                              {
                                  pagesToDestroy.push_back(std::move(page));
                                  return true;
                              }
                              return false;
                          });
        }
    }

    // Destroy the pages now (outside the mutex lock).
    pagesToDestroy.clear();
}

UploadAllocator::UploadAllocator(UploadPool& pool)
    : pool(pool)
{
}

UploadAllocation UploadAllocator::Allocate(u64 byteSize, u64 alignment)
{
    VEX_ASSERT(byteSize > 0, "Must allocate at least one byte, you allocated {}.", byteSize);
    if (byteSize > pool->GetPageByteSize())
    {
        auto it = pages.insert(pages.begin(), pool->AcquirePage(byteSize));
        return Suballocate(*it, byteSize, alignment);
    }

    if (pages.empty() || !Fits(pages.back(), byteSize, alignment))
    {
        pages.push_back(pool->AcquirePage(pool->GetPageByteSize()));
    }
    return Suballocate(pages.back(), byteSize, alignment);
}

void UploadAllocator::OnSubmit(const SyncToken& submitToken)
{
    if (pages.empty())
    {
        return;
    }
    pool->ReleasePages(std::move(pages), submitToken);
}

UploadAllocation UploadAllocator::Suballocate(UploadPage& page, u64 byteSize, u64 alignment)
{
    u64 alignedOffset = ByteUtil::AlignUp(page.offset, alignment);
    page.offset = alignedOffset + byteSize;
    return UploadAllocation{
        .range =
            RHIBufferRange{
                .buffer = page.buffer,
                .byteOffset = alignedOffset,
                .byteSize = byteSize,
            },
        .data = page.buffer->GetMappedData().subspan(alignedOffset, byteSize),
    };
}

bool UploadAllocator::Fits(const UploadPage& page, u64 byteSize, u64 alignment)
{
    return ByteUtil::AlignUp(page.offset, alignment) + byteSize <= page.buffer->GetDesc().byteSize;
}

} // namespace vex