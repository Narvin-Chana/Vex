#pragma once

#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIFence.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

class DX12Fence final : public RHIFence
{
public:
    explicit DX12Fence(ComPtr<DX12Device>& device);
    ~DX12Fence() override;

    ComPtr<ID3D12Fence1> fence;

    HANDLE eventHandle = nullptr;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIFence>
{
    using Type = dx12::DX12Fence;
};
