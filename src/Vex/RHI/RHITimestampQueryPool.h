#pragma once

#include <memory>

#include <Vex/Core/QueueType.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

// Each query has two timestamps: begin and end.
class RHITimestampQueryPool : public RHIObject
{
public:
    ~RHITimestampQueryPool() override;

    RHITimestampQueryPool(const RHITimestampQueryPool&) = delete;
    RHITimestampQueryPool& operator=(const RHITimestampQueryPool&) = delete;
    RHITimestampQueryPool(RHITimestampQueryPool&&) = delete;
    RHITimestampQueryPool& operator=(RHITimestampQueryPool&&) = delete;

    // Theoretical limit on QueryHandle is 16,777,215 values.
    static constexpr u32 MaxQueryCount = 100'000;

    // Holds the resolved timestamps, two per query.
    RHIBuffer& GetTimestampBuffer();

#pragma region API-Specific
    // Returns the tick rate in ticks/seconds.
    double GetTimestampFrequency(QueueType queueType);
#pragma endregion

protected:
    explicit RHITimestampQueryPool(RHI& rhi);

    std::unique_ptr<RHIBuffer> timestampBuffer;
    NonNullPtr<RHI> rhi;
};

} // namespace vex
