#pragma once
#include <Vex/RHI/RHITimestampQueryPool.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

class DX12TimestampQueryPool final : public RHITimestampQueryPool
{
public:
    ComPtr<ID3D12QueryHeap> heap;

public:
    DX12TimestampQueryPool(RHI& rhi, RHIAllocator& allocator);

    ID3D12QueryHeap* GetNativeQueryHeap()
    {
        return heap.Get();
    }
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHITimestampQueryPool>
{
    using Type = dx12::DX12TimestampQueryPool;
};
