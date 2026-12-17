#pragma once

#include <array>
#include <memory>
#include <mutex>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>
#include <Vex/RHI/Synchronization.h>

namespace vex
{

class RHICommandPool : public RHIObject
{
public:
    RHICommandPool(const RHICommandPool&) = delete;
    RHICommandPool& operator=(const RHICommandPool&) = delete;
    RHICommandPool(RHICommandPool&&) = delete;
    RHICommandPool& operator=(RHICommandPool&&) = delete;

    // Available -> Recording
    NonNullPtr<RHICommandList> GetOrCreateCommandList(QueueType queueType);
    // Recording -> Submitted
    void OnCommandListsSubmitted(Span<const NonNullPtr<RHICommandList>> submits, Span<const SyncToken> syncTokens);
    // Submitted -> Available
    void ReclaimCommandLists();

protected:
    explicit RHICommandPool(RHI& rhi);

    std::vector<std::unique_ptr<RHICommandList>>& GetCommandLists(QueueType queueType);

    NonNullPtr<RHI> rhi;
    std::unique_ptr<std::mutex> mutex = std::make_unique<std::mutex>();
    std::array<std::vector<std::unique_ptr<RHICommandList>>, QueueTypes::Count> commandListsPerQueue;
};

} // namespace vex