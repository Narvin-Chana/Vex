#pragma once

#include <array>
#include <memory>
#include <mutex>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

class CommandListPool
{
public:
    explicit CommandListPool(RHI& rhi);
    ~CommandListPool();

    CommandListPool(const CommandListPool&) = delete;
    CommandListPool& operator=(const CommandListPool&) = delete;
    CommandListPool(CommandListPool&&) = delete;
    CommandListPool& operator=(CommandListPool&&) = delete;

    // Available -> Recording
    NonNullPtr<RHICommandList> GetOrCreateCommandList(QueueType queueType);
    // Recording -> Submitted
    void OnCommandListsSubmitted(Span<const NonNullPtr<RHICommandList>> submits, Span<const SyncToken> syncTokens);
    // Submitted -> Available
    void ReclaimCommandLists();

private:
    enum class State : u8
    {
        Available,
        Recording,
        Submitted,
    };

    struct Entry
    {
        std::unique_ptr<RHICommandList> commandList;
        State state = State::Available;
        std::vector<SyncToken> syncTokens;
    };

    NonNullPtr<RHI> rhi;
    std::mutex mutex;
    std::array<std::vector<Entry>, QueueTypes::Count> entriesPerQueue;
};

} // namespace vex
