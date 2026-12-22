#include "TimestampQueryPool.h"

#include <algorithm>
#include <vector>

#include <Vex/Core/MappedMemory.h>
#include <VexMacros.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHITimestampQueryPool.h>

namespace vex
{

TimestampQueryPool::TimestampQueryPool(RHI& rhi)
    : rhi{ rhi }
    , rhiPool{ rhi.CreateTimestampQueryPool() }
{
    inFlightQueries.Resize(RHITimestampQueryPool::MaxQueryCount);
}

TimestampQueryPool::~TimestampQueryPool() = default;

QueryHandle TimestampQueryPool::BeginQuery(RHICommandList& cmdList)
{
    if (inFlightQueries.ElementCount() == RHITimestampQueryPool::MaxQueryCount)
    {
        ResolveQueries();
        CleanupQueries();
        VEX_CHECK(inFlightQueries.ElementCount() != RHITimestampQueryPool::MaxQueryCount,
                  "Unable to make room for new timestamp query. Max in flight unresolved queries reached");
    }
    const QueryHandle handle = inFlightQueries.AllocateElement({ GInfiniteSyncTokens[cmdList.GetQueue()], false });
    cmdList.BeginTimestampQuery(*rhiPool, static_cast<u32>(handle.GetIndex()));
    return handle;
}

void TimestampQueryPool::EndQuery(RHICommandList& cmdList, QueryHandle handle)
{
    cmdList.EndTimestampQuery(*rhiPool, static_cast<u32>(handle.GetIndex()));
}

std::expected<Query, QueryStatus> TimestampQueryPool::GetQueryData(QueryHandle handle)
{
    ResolveQueries();

    if (const auto it = resolvedQueries.find(handle); it != resolvedQueries.end())
    {
        return it->second.query;
    }

    if (inFlightQueries.IsValid(handle))
    {
        return std::unexpected{ QueryStatus::NotReady };
    }

    return std::unexpected{ QueryStatus::OutOfDate };
}

void TimestampQueryPool::CleanupQueries()
{
    generation++;

    std::vector<QueryHandle> inFlightHandlesToFree;
    for (auto it = inFlightQueries.begin(); it != inFlightQueries.end(); ++it)
    {
        if (it->isRegistered)
        {
            inFlightHandlesToFree.push_back(it.GetHandle());
        }
    }
    inFlightQueries.FreeElementBatch(inFlightHandlesToFree);

    std::erase_if(resolvedQueries,
                  [this](const auto& entry) { return generation > 1 && entry.second.generation < generation - 1; });
}

void TimestampQueryPool::FetchQueriesTimestamps(RHICommandList& cmdList, Span<QueryHandle> handles)
{
    struct QueryRange
    {
        u64 begin;
        u64 count;
    };

    // Sorting keeps the resolved ranges as compact as possible.
    std::ranges::sort(handles, {}, &QueryHandle::GetIndex);

    std::vector<QueryRange> ranges{ { .begin = handles.begin()->GetIndex(), .count = 1 } };
    for (auto it = std::next(handles.begin()); it != handles.end(); ++it)
    {
        QueryRange& currentRange = ranges.back();
        if (it->GetIndex() != currentRange.begin + currentRange.count)
        {
            ranges.push_back({ .begin = it->GetIndex(), .count = 1 });
        }
        else
        {
            currentRange.count++;
        }
    }

    RHIBuffer& timestampBuffer = rhiPool->GetTimestampBuffer();
    cmdList.EmitBarriers({ RHIBufferBarrier{
                             .buffer = timestampBuffer,
                             .barrier = { .srcSync = BarrierSync::Copy,
                                          .dstSync = BarrierSync::Copy,
                                          .srcAccess = BarrierAccess::CopySource,
                                          .dstAccess = BarrierAccess::CopyDest },
                         } },
                         {},
                         {});

    for (const QueryRange& range : ranges)
    {
        cmdList.ResolveTimestampQueries(*rhiPool, static_cast<u32>(range.begin), static_cast<u32>(range.count));
    }

    cmdList.EmitBarriers({ RHIBufferBarrier{
                             .buffer = timestampBuffer,
                             .barrier = { .srcSync = BarrierSync::Copy,
                                          .dstSync = BarrierSync::Copy,
                                          .srcAccess = BarrierAccess::CopyDest,
                                          .dstAccess = BarrierAccess::CopySource },
                         } },
                         {},
                         {});
}

void TimestampQueryPool::UpdateSyncTokens(SyncToken token, Span<const QueryHandle> handles)
{
    for (QueryHandle handle : handles)
    {
        inFlightQueries[handle].token = token;
    }
}

void TimestampQueryPool::ResolveQueries()
{
    const MappedMemory mem{ rhiPool->GetTimestampBuffer().GetMappedData() };
    std::span mappedRange = { reinterpret_cast<const u64*>(mem.GetMappedRange().data()),
                              RHITimestampQueryPool::MaxQueryCount * 2 };

    for (auto it = inFlightQueries.begin(); it != inFlightQueries.end(); ++it)
    {
        QueryHandle handle = it.GetHandle();
        if (!it->isRegistered && rhi->IsTokenComplete(it->token))
        {
            it->isRegistered = true;

            const u64* data = &mappedRange[handle.GetIndex() * 2];
            const u64 deltaTimestamp = data[1] - data[0];

            VEX_ASSERT(!resolvedQueries.contains(handle));
            const double milliseconds = (deltaTimestamp / rhiPool->GetTimestampFrequency(it->token.queueType)) * 1000.0;
            resolvedQueries.emplace(handle, RegisteredQuery{ Query{ milliseconds, deltaTimestamp }, generation });
        }
    }
}

} // namespace vex
