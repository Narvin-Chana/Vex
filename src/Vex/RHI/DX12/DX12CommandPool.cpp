#include "DX12CommandPool.h"

#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/WString.h>

#include <Vex/RHI/DX12/DX12CommandList.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>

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

std::unique_ptr<RHICommandList> RHICommandPool::CreateCommandList(QueueType queueType, std::string_view name)
{
    auto& self = Impl();
    auto cmdList = std::make_unique<dx12::DX12CommandList>(self.ctx, queueType);
    if (self.ctx->settings->creation.enableNamedGPUResources)
    {
        chk << cmdList->GetNativeCommandList()->SetName(PlatformUtil::StringToWString(std::string(name)).c_str());
    }
    return cmdList;
}

} // namespace vex
