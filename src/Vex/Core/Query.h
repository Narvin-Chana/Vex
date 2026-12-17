#pragma once

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Handle.h>

namespace vex
{

enum class QueryStatus
{
    // Result was not returned by GPU yet
    NotReady,
    // Resolved query data was cleaned up due to long lifetime
    OutOfDate
};

struct Query
{
    double durationMs;
    u64 timestampInterval;
};

struct QueryHandle : Handle64<QueryHandle>
{
};

inline constexpr QueryHandle GInvalidQueryHandle{};

} // namespace vex
