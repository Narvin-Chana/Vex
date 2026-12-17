#pragma once

#include <Vex/RHI/RHICommandList.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

class DX12CommandList final : public RHICommandList
{
public:
    DX12CommandList(NonNullPtr<DX12GPUContext> ctx, QueueType type);

    ComPtr<ID3D12GraphicsCommandList10>& GetNativeCommandList()
    {
        return commandList;
    }

    NonNullPtr<DX12GPUContext> ctx;
    bool emitGPUScopedEvents = false;
    ComPtr<ID3D12GraphicsCommandList10> commandList;

    // Underlying memory of the command list.
    ComPtr<ID3D12CommandAllocator> commandAllocator;

    // DX12 command lists have a single pipeline state slot shared by graphics, compute and ray tracing pipelines.
    ID3D12DeviceChild* boundPipelineState = nullptr;

    // Avoid re-allocating vectors on each barrier emit, instead we keep vectors here and clear/reserve.
    std::vector<D3D12_BUFFER_BARRIER> scratchBufferBarriers;
    std::vector<D3D12_TEXTURE_BARRIER> scratchTextureBarriers;
    std::vector<D3D12_BARRIER_GROUP> scratchBarrierGroups;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHICommandList>
{
    using Type = dx12::DX12CommandList;
};
