#include "RHICommandList.h"

#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHIImpl/RHITimestampQueryPool.h>
#include <Vex/RHI/RHITexture.h>

namespace vex
{

void RHICommandList::Open()
{
    if (isOpen)
    {
        VEX_LOG(Fatal, "Attempting to open an already open command list.");
        return;
    }

    BeginRecording();
    isOpen = true;
}

void RHICommandList::Close()
{
    if (!isOpen)
    {
        VEX_LOG(Fatal, "Attempting to close an already closed command list.");
        return;
    }

    if (!queries.empty())
    {
        queryPool->FetchQueriesTimestamps(*this, queries);
    }

    EndRecording();
    isOpen = false;
}

void RHICommandList::Copy(RHIBuffer& src, RHIBuffer& dst)
{
    Copy(src, dst, BufferCopyDesc{ 0, 0, src.GetDesc().byteSize });
}

void RHICommandList::Copy(RHIBuffer& src, RHITexture& dst)
{
    std::vector<BufferTextureCopyDesc> bufferToTextureCopies = BufferTextureCopyDesc::AllMips(dst.GetDesc());

    Copy(src, dst, bufferToTextureCopies);
}

void RHICommandList::Copy(RHITexture& src, RHIBuffer& dst)
{
    std::vector<BufferTextureCopyDesc> bufferToTextureCopies = BufferTextureCopyDesc::AllMips(src.GetDesc());

    Copy(src, dst, bufferToTextureCopies);
}

void RHICommandList::SetSyncTokens(Span<const SyncToken> tokens)
{
    syncTokens = { tokens.begin(), tokens.end() };
}

void RHICommandList::UpdateTimestampQueryTokens(SyncToken token)
{
    if (queryPool)
    {
        queryPool->UpdateSyncTokens(token, queries);
    }
    queries.clear();
}

bool RHICommandList::SupportsBindPoint(CommandListBindPoint bindPoint) const
{
    switch (type)
    {
    case QueueTypes::Graphics:
    {
        return true;
    }
    case QueueType::Compute:
    {
        return bindPoint == CommandListBindPoint::Compute;
    }
    default:
    {
        return false;
    }
    }
}

} // namespace vex