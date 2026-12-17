#pragma once

#include <array>
#include <memory>
#include <mutex>
#include <vector>

#include <Vex/Containers/Span.h>
#include <Vex/Synchronization.h>
#include <Vex/Utility/NonNullPtr.h>

#include <RHI/RHIFwd.h>

namespace vex
{

class RHICommandPoolBase
{
public:
    explicit RHICommandPoolBase(RHI& rhi);
    // Available -> Recording
    virtual NonNullPtr<RHICommandList> GetOrCreateCommandList(QueueType queueType) = 0;
    // Recording -> Submitted
    void OnCommandListsSubmitted(Span<const NonNullPtr<RHICommandList>> submits, Span<const SyncToken> syncTokens);
    // Submitted -> Available
    void ReclaimCommandLists();

protected:
    std::vector<std::unique_ptr<RHICommandList>>& GetCommandLists(QueueType queueType);

    NonNullPtr<RHI> rhi;
    std::unique_ptr<std::mutex> mutex = std::make_unique<std::mutex>();
    std::array<std::vector<std::unique_ptr<RHICommandList>>, QueueTypes::Count> commandListsPerQueue;
};

} // namespace vex