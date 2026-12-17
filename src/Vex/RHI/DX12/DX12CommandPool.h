#pragma once

#include <Vex/RHI/RHICommandPool.h>

#include <Vex/RHI/DX12/DX12CommandList.h>

namespace vex::dx12
{
struct DX12GPUContext;

// The DX12 command pool uses a command list reuse strategy, since each command list possesses its own memory.
class DX12CommandPool final : public RHICommandPool
{
public:
    DX12CommandPool(RHI& rhi, NonNullPtr<DX12GPUContext> ctx);

    NonNullPtr<DX12GPUContext> ctx;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHICommandPool>
{
    using Type = dx12::DX12CommandPool;
};
