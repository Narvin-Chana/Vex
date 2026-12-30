#pragma once

#include <Vex/Core/QueueType.h>

#include <Vex/RHI/RHIBarrier.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

D3D12_BARRIER_SYNC BarrierSyncToDX12(Flags<BarrierSync> barrierSync);
D3D12_BARRIER_ACCESS BarrierAccessToDX12(Flags<BarrierAccess> barrierAccess, QueueType queueType);
D3D12_BARRIER_LAYOUT TextureLayoutToDX12(TextureLayout textureLayout);

} // namespace vex::dx12