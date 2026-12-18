#pragma once

#include <expected>
#include <memory>
#include <unordered_map>

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Query.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

class TimestampQueryPool
{
public:
    explicit TimestampQueryPool(RHI& rhi);
    ~TimestampQueryPool();

    TimestampQueryPool(const TimestampQueryPool&) = delete;
    TimestampQueryPool& operator=(const TimestampQueryPool&) = delete;
    TimestampQueryPool(TimestampQueryPool&&) = delete;
    TimestampQueryPool& operator=(TimestampQueryPool&&) = delete;

    QueryHandle BeginQuery(RHICommandList& cmdList);
    void EndQuery(RHICommandList& cmdList, QueryHandle handle);

    // Copies the timestamps of the queries to the readback buffer, must be recorded before the command list closes.
    void FetchQueriesTimestamps(RHICommandList& cmdList, Span<QueryHandle> handles);
    void UpdateSyncTokens(SyncToken token, Span<const QueryHandle> handles);

    // Returns the values for that specific handle or a status on the state of it.
    std::expected<Query, QueryStatus> GetQueryData(QueryHandle handle);

private:
    // Cleans up the resolved queries map of the generation - 2 queries (they are very old), this is mostly to save
    // memory. This also flushes registered in flight queries to make them reusable later.
    void CleanupQueries();
    // Copies the queries that are completed from the mapped buffer memory to the cache.
    void ResolveQueries();

    struct InFlightQuery
    {
        SyncToken token;
        bool isRegistered = false;
    };

    struct RegisteredQuery
    {
        Query query;
        u32 generation;
    };

    NonNullPtr<RHI> rhi;
    std::unique_ptr<RHITimestampQueryPool> rhiPool;
    FreeList<InFlightQuery, QueryHandle> inFlightQueries;
    std::unordered_map<QueryHandle, RegisteredQuery> resolvedQueries;
    u32 generation = 0;
};

} // namespace vex
