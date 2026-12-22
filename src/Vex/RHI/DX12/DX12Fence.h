#pragma once

#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIFence.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

class DX12Fence final : public RHIFenceBase
{
public:
    explicit DX12Fence(ComPtr<DX12Device>& device);
    ~DX12Fence();

    DX12Fence(const DX12Fence&) = delete;
    DX12Fence& operator=(const DX12Fence&) = delete;

    DX12Fence(DX12Fence&& other);
    DX12Fence& operator=(DX12Fence&& other);

    virtual u64 GetValue() const override;
    // Blocks CPU until the GPU signals the requested fence value.
    virtual void WaitOnCPU(u64 value) const override;
    virtual void SignalOnCPU(u64 value) override;

    ComPtr<ID3D12Fence1> fence;

private:
    HANDLE eventHandle = nullptr;
};

} // namespace vex::dx12