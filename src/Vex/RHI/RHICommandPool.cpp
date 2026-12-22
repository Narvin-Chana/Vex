#include "RHICommandPool.h"

#include <algorithm>
#include <format>

#include <Vex/Core/Logger.h>
#include <VexMacros.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHICommandList.h>

namespace vex
{

RHICommandPool::~RHICommandPool() = default;

RHICommandPool::RHICommandPool(RHI& rhi)
    : rhi(rhi)
{
}

NonNullPtr<RHICommandList> RHICommandPool::GetOrCreateCommandList(QueueType queueType)
{
    const std::scoped_lock lock{ mutex };

    auto& commandLists = GetCommandLists(queueType);
    auto it = std::ranges::find_if(commandLists,
                                   [](const std::unique_ptr<RHICommandList>& cmdList)
                                   { return cmdList->GetState() == RHICommandListState::Available; });
    if (it == commandLists.end())
    {
        commandLists.push_back(
            CreateCommandList(queueType, std::format("CommandList: {}_{}", queueType, commandLists.size())));
        it = std::prev(commandLists.end());
        VEX_LOG(Verbose, "Created new command list for queue {}", queueType);
    }

    RHICommandList& cmdList = **it;
    cmdList.SetState(RHICommandListState::Recording);
    return cmdList;
}

void RHICommandPool::OnCommandListsSubmitted(Span<const NonNullPtr<RHICommandList>> submits,
                                             Span<const SyncToken> syncTokens)
{
    const std::scoped_lock lock{ mutex };

    // Save the state of the newly submitted command lists
    for (u32 i = 0; i < submits.size(); ++i)
    {
        auto& cmdList = submits[i];
        cmdList->SetState(RHICommandListState::Submitted);
        cmdList->SetSyncTokens(syncTokens);
    }
}

void RHICommandPool::ReclaimCommandLists()
{
    const std::scoped_lock lock{ mutex };

    for (u32 i = 0; i < QueueTypes::Count; ++i)
    {
        for (auto& pool = GetCommandLists(static_cast<QueueType>(i)); auto& cmdList : pool)
        {
            // We can only reclaim submitted command lists.
            if (cmdList->GetState() == RHICommandListState::Submitted)
            {
                bool areAllTokensComplete = true;
                for (auto tokens = cmdList->GetSyncTokens(); auto& token : tokens)
                {
                    if (!rhi->IsTokenComplete(token))
                    {
                        areAllTokensComplete = false;
                        break;
                    }
                }

                if (areAllTokensComplete)
                {
                    // Work is done, can now mark as available (and thus reclaim the command list for future CPU use).
                    cmdList->SetState(RHICommandListState::Available);
                }
            }
        }
    }
}

std::vector<std::unique_ptr<RHICommandList>>& RHICommandPool::GetCommandLists(QueueType queueType)
{
    return commandListsPerQueue[queueType];
}

} // namespace vex