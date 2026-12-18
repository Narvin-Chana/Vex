#include "CommandListPool.h"

#include <algorithm>
#include <format>

#include <Vex/Core/Logger.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHICommandList.h>

namespace vex
{

CommandListPool::CommandListPool(RHI& rhi)
    : rhi(rhi)
{
}

CommandListPool::~CommandListPool() = default;

NonNullPtr<RHICommandList> CommandListPool::GetOrCreateCommandList(QueueType queueType)
{
    const std::scoped_lock lock{ mutex };
    std::vector<Entry>& entries = entriesPerQueue[queueType];

    auto it = std::ranges::find(entries, State::Available, &Entry::state);
    if (it == entries.end())
    {
        entries.push_back(
            { .commandList =
                  rhi->CreateCommandList(queueType, std::format("CommandList: {}_{}", queueType, entries.size())) });
        it = std::prev(entries.end());
        VEX_LOG(Verbose, "Created new command list for queue {}", queueType);
    }

    it->state = State::Recording;
    return *it->commandList;
}

void CommandListPool::OnCommandListsSubmitted(Span<const NonNullPtr<RHICommandList>> submits,
                                              Span<const SyncToken> syncTokens)
{
    const std::scoped_lock lock{ mutex };
    for (const NonNullPtr<RHICommandList>& commandList : submits)
    {
        std::vector<Entry>& entries = entriesPerQueue[commandList->GetQueue()];
        auto it = std::ranges::find(entries, &*commandList, [](const Entry& entry) { return entry.commandList.get(); });
        VEX_ASSERT(it != entries.end(), "Submitted a command list that does not come from this pool.");
        it->state = State::Submitted;
        it->syncTokens.assign(syncTokens.begin(), syncTokens.end());
    }
}

void CommandListPool::ReclaimCommandLists()
{
    const std::scoped_lock lock{ mutex };
    for (std::vector<Entry>& entries : entriesPerQueue)
    {
        for (Entry& entry : entries)
        {
            if (entry.state == State::Submitted &&
                std::ranges::all_of(entry.syncTokens,
                                    [this](const SyncToken& token) { return rhi->IsTokenComplete(token); }))
            {
                entry.state = State::Available;
            }
        }
    }
}

} // namespace vex
