#include "DX12Fence.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>

namespace vex::dx12
{

DX12Fence::DX12Fence(ComPtr<DX12Device>& device)
    : eventHandle(CreateEvent(nullptr, FALSE, FALSE, nullptr))
{
    chk << device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence));
}

DX12Fence::~DX12Fence()
{
    if (eventHandle != nullptr)
    {
        CloseHandle(eventHandle);
    }
}

} // namespace vex::dx12

namespace vex
{

u64 RHIFence::GetValue() const
{
    auto& fence = Impl().fence;
    return fence->GetCompletedValue();
}

void RHIFence::WaitOnCPU(u64 value) const
{
    auto& fence = Impl().fence;
    auto& eventHandle = Impl().eventHandle;
    if (GetValue() < value)
    {
        chk << fence->SetEventOnCompletion(value, eventHandle);
        WaitForSingleObjectEx(eventHandle, INFINITE, false);
    }
}

void RHIFence::SignalOnCPU(u64 value)
{
    auto& fence = Impl().fence;
    fence->Signal(value);
}

} // namespace vex
