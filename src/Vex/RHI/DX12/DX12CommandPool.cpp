#include "DX12CommandPool.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/Formattable.h>
#include <Vex/Core/Utility/WString.h>
#include <VexMacros.h>

#include <Vex/RHI/DX12/DX12RHI.h>

namespace vex::dx12
{

DX12CommandPool::DX12CommandPool(RHI& rhi, NonNullPtr<DX12GPUContext> ctx)
    : RHICommandPool{ rhi }
    , ctx{ ctx }
{
}

} // namespace vex::dx12

namespace vex
{

NonNullPtr<RHICommandList> RHICommandPool::GetOrCreateCommandList(QueueType queueType)
{
    const std::scoped_lock lock{ *mutex };

    RHICommandList* cmdListPtr;

    auto& pool = GetCommandLists(queueType);
    if (auto res = std::ranges::find_if(pool,
                                        [](const std::unique_ptr<RHICommandList>& cmdList)
                                        { return cmdList->GetState() == RHICommandListState::Available; });
        res != pool.end())
    {
        // Reserve the available command list.
        cmdListPtr = res->get();
    }
    else
    {
        // No more available command lists, create and return a new one.
        pool.push_back(std::make_unique<dx12::DX12CommandList>(Impl().ctx, queueType));
        cmdListPtr = pool.back().get();
        if (Impl().ctx->settings->creation.enableNamedGPUResources)
        {
            chk << cmdListPtr->Impl().GetNativeCommandList()->SetName(
                PlatformUtil::StringToWString(
                    std::format("CommandList: {}_{}", magic_enum::enum_name(queueType), pool.size() - 1))
                    .c_str());
        }
        VEX_LOG(Verbose, "Created new command list for queue {}", magic_enum::enum_name(queueType));
    }

    VEX_ASSERT(cmdListPtr != nullptr);
    cmdListPtr->SetState(RHICommandListState::Recording);

    return NonNullPtr(cmdListPtr);
}

} // namespace vex
