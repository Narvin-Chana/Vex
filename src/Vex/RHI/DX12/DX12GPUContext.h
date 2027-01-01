#pragma once

#include <memory>

#include <Vex/Core/DeviceSettings.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIAllocator.h>
#include <Vex/RHI/RHIDescriptorPool.h>
#include <Vex/RHI/RHIResourceLayout.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
class DX12PhysicalDevice;

struct DX12GPUContext
{
    ComPtr<DX12Device> device;
    NonNullPtr<DX12PhysicalDevice> physicalDevice;
    NonNullPtr<DeviceSettings> settings;

    std::unique_ptr<RHIAllocator> allocator;
    std::unique_ptr<RHIDescriptorPool> descriptorPool;
    std::unique_ptr<RHIResourceLayout> resourceLayout;
};

} // namespace vex::dx12