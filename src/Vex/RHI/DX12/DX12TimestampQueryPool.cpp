#include "DX12TimestampQueryPool.h"

#include <Vex/Core/Platform/Windows/HRChecker.h>

#include <Vex/RHI/DX12/DX12CommandList.h>
#include <Vex/RHI/DX12/DX12RHI.h>

namespace vex::dx12
{

DX12TimestampQueryPool::DX12TimestampQueryPool(RHI& rhi, RHIAllocator& allocator)
    : RHITimestampQueryPool(rhi, allocator)
{
    D3D12_QUERY_HEAP_DESC heapDesc{};
    heapDesc.Count = MaxInFlightQueriesCount * 2;
    heapDesc.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    chk << rhi.Impl().GetNativeDevice()->CreateQueryHeap(&heapDesc, IID_PPV_ARGS(heap.GetAddressOf()));
}

} // namespace vex::dx12

namespace vex
{

double RHITimestampQueryPool::GetTimestampPeriod(QueueType queueType)
{
    u64 frequency;
    rhi->Impl().GetNativeQueue(queueType)->GetTimestampFrequency(&frequency);
    return static_cast<double>(frequency);
}

} // namespace vex
