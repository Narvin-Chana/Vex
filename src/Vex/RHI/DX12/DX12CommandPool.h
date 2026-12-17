#pragma once

#include <Vex/RHI/RHICommandPool.h>

#include <Vex/RHI/DX12/DX12CommandList.h>

namespace vex::dx12
{
struct DX12GPUContext;

// The DX12 command pool uses a command list reuse strategy, since each command list possesses its own memory.
class DX12CommandPool final : public RHICommandPoolBase
{
public:
    DX12CommandPool(RHI& rhi, NonNullPtr<DX12GPUContext> ctx);
    DX12CommandPool(DX12CommandPool&&) = default;
    DX12CommandPool& operator=(DX12CommandPool&&) = default;

    virtual NonNullPtr<RHICommandList> GetOrCreateCommandList(QueueType queueType) override;

private:
    NonNullPtr<DX12GPUContext> ctx;
};

} // namespace vex::dx12