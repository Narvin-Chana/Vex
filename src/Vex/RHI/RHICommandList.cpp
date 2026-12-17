#include "RHICommandList.h"

#include <Vex/RHI/RHIImpl/RHIBuffer.h>
#include <Vex/RHI/RHIImpl/RHITexture.h>
#include <Vex/RHI/RHIImpl/RHITimestampQueryPool.h>

namespace vex
{

void RHICommandListBase::Open()
{
    if (isOpen)
    {
        VEX_LOG(Fatal, "Attempting to open an already open command list.");
        return;
    }

    isOpen = true;
}

void RHICommandListBase::Close()
{
    if (!isOpen)
    {
        VEX_LOG(Fatal, "Attempting to close an already closed command list.");
        return;
    }

    if (!queries.empty())
    {
        queryPool->FetchQueriesTimestamps(reinterpret_cast<RHICommandList&>(*this), queries);
    }

    isOpen = false;
}

void RHICommandListBase::Copy(RHITexture& src, RHITexture& dst)
{
    Copy(src, dst, { TextureCopyDesc{} });
}

void RHICommandListBase::Copy(RHIBuffer& src, RHIBuffer& dst)
{
    Copy(src, dst, BufferCopyDesc{ 0, 0, src.GetDesc().byteSize });
}

void RHICommandListBase::Copy(RHIBuffer& src, RHITexture& dst)
{
    std::vector<BufferTextureCopyDesc> bufferToTextureCopies = BufferTextureCopyDesc::AllMips(dst.GetDesc());

    for (const auto& copy : bufferToTextureCopies)
    {
        TextureCopyUtil::ValidateBufferTextureCopyDesc(src.GetDesc(), dst.GetDesc(), copy);
    }

    Copy(src, dst, bufferToTextureCopies);
}

void RHICommandListBase::Copy(RHITexture& src, RHIBuffer& dst)
{
    std::vector<BufferTextureCopyDesc> bufferToTextureCopies = BufferTextureCopyDesc::AllMips(src.GetDesc());

    for (const auto& copy : bufferToTextureCopies)
    {
        TextureCopyUtil::ValidateBufferTextureCopyDesc(dst.GetDesc(), src.GetDesc(), copy);
    }

    Copy(src, dst, bufferToTextureCopies);
}

void RHICommandListBase::SetSyncTokens(Span<const SyncToken> tokens)
{
    syncTokens = { tokens.begin(), tokens.end() };
}

void RHICommandListBase::UpdateTimestampQueryTokens(SyncToken token)
{
    if (queryPool)
    {
        queryPool->UpdateSyncTokens(token, queries);
    }
    queries.clear();
}

bool RHICommandListBase::SupportsBindPoint(CommandListBindPoint bindPoint) const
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