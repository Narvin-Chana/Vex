#pragma once

#include <atomic>

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
class DX12PhysicalDevice;

struct DX12GPUContext
{
    ComPtr<DX12Device> device;
    NonNullPtr<DX12PhysicalDevice> physicalDevice;
    std::atomic<bool> emitGPUScopedEvents = !VEX_SHIPPING;
};

} // namespace vex::dx12