#pragma once

#include <expected>
#include <memory>
#include <unordered_map>

#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Query.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHITimestampQueryPool : public RHIObject
{
protected:
    // Increase this value if we reach the max Handle too fast.
    // Theoretical limit on Handle is 16,777,215 values
    static constexpr u32 MaxInFlightQueriesCount = 100'000;
    // Each query has two timestamps: begin and end
    static constexpr u32 MaxInFlightTimestampCount = 2 * MaxInFlightQueriesCount;

    struct InFlightQuery
    {
        SyncToken token;
        bool isRegistered = false;
    };
    FreeList<InFlightQuery, QueryHandle> inFlightQueries;

    struct RegisteredQuery
    {
        Query query;
        u32 generation;
    };
    std::unordered_map<QueryHandle, RegisteredQuery> resolvedQueries;

    std::unique_ptr<RHIBuffer> timestampBuffer;
    u32 generation;

    NonNullPtr<RHI> rhi;

    // Returns the tick rate in ticks/seconds
    double GetTimestampPeriod(QueueType queueType);

    // Cleans up the resolved queries map of the generation - 2 queries. (They are very old)
    // This is mostly to save memory. We could store them forever if we decided to until we have handle limitations
    // This also flushes registered in flight queries to make them reusable later
    void CleanupQueries();
    // Copies the queries that are completed from the mapped buffer memory to the cache
    void ResolveQueries();

protected:
    RHITimestampQueryPool(RHI& rhi, RHIAllocator& allocator);

public:
    ~RHITimestampQueryPool() override;
    RHITimestampQueryPool(const RHITimestampQueryPool&) = delete;
    RHITimestampQueryPool& operator=(const RHITimestampQueryPool&) = delete;
    RHITimestampQueryPool(RHITimestampQueryPool&&) = delete;
    RHITimestampQueryPool& operator=(RHITimestampQueryPool&&) = delete;

    // Transfer recorded data from GPU to mappable buffer for a specific set of queries on a command list
    void FetchQueriesTimestamps(RHICommandList& cmdList, Span<QueryHandle> handles);
    // Updates the given queries with the provided sync token
    void UpdateSyncTokens(SyncToken token, Span<const QueryHandle> queries);
    // Allocates a query
    QueryHandle AllocateQuery(QueueType queueType);

    // Returns the values for that specific handle or a status on the state of it.
    std::expected<Query, QueryStatus> GetQueryData(QueryHandle handle);

    RHIBuffer& GetTimestampBuffer();
};

} // namespace vex
