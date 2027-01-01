#include "RHICommandList.h"

#include <VexMacros.h>

#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHITexture.h>
#include <Vex/RHI/RHITimestampQueryPool.h>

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

void RHICommandList::BeginEvent(const char* label, std::array<float, 3> color)
{
    if (emitGPUScopedEvents)
    {
        EmitBeginEvent(label, color);
    }
}

void RHICommandList::EndEvent()
{
    VEX_CHECK(IsOpen(),
              "Error: The command list is already closed! Make sure to only submit your command list once "
              "all VEX_GPU_SCOPED_EVENTs are destroyed.");
    if (emitGPUScopedEvents)
    {
        EmitEndEvent();
    }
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