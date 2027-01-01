#pragma once

#include <Vex/Core/DeviceSettings.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
class DX12PhysicalDevice;

struct DX12GPUContext
{
    ComPtr<DX12Device> device;
    NonNullPtr<DX12PhysicalDevice> physicalDevice;
    NonNullPtr<DeviceSettings> settings;
};

} // namespace vex::dx12