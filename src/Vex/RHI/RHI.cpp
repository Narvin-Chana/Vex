#include "RHI.h"

#include <algorithm>

#include <Vex/Core/Logger.h>

#include <Vex/RHI/PhysicalDevice.h>

namespace vex
{

std::unique_ptr<RHI> CreateRHI(const CreateRHIDesc& desc)
{
    if (GPhysicalDevice)
    {
        VEX_LOG(Fatal, "Cannot launch multiple instances of Vex...");
    }

    std::unique_ptr<RHI> rhi = RHI::CreateBackend(desc);

    std::vector<std::unique_ptr<RHIPhysicalDevice>> physicalDevices = RHI::EnumeratePhysicalDevices();
    if (physicalDevices.empty())
    {
        VEX_LOG(Fatal,
                "The underlying graphics API was unable to find at least one physical device. Most likely due to not "
                "having Vex required features (see Vex documentation for required features)");
    }

    if (desc.specifiedDevice)
    {
        auto it = std::ranges::find_if(physicalDevices,
                                       [&](const std::unique_ptr<RHIPhysicalDevice>& device)
                                       { return device->info == *desc.specifiedDevice; });
        if (it != physicalDevices.end())
        {
            GPhysicalDevice = std::move(*it);
        }
        else
        {
            VEX_LOG(Fatal,
                    "Provided device to graphics was not found internally. The device specified should be valid when "
                    "creating the Graphics.");
        }
    }

    if (!GPhysicalDevice)
    {
        // Obtain the best physical device.
        std::ranges::sort(physicalDevices, [](const auto& l, const auto& r) { return *l > *r; });

        GPhysicalDevice = std::move(physicalDevices[0]);
    }

#if !VEX_SHIPPING
    GPhysicalDevice->DumpPhysicalDeviceInfo();
#endif

    rhi->InitDevice();

    return rhi;
}

std::vector<PhysicalDeviceInfo> GetSupportedDevices()
{
    std::vector<std::unique_ptr<RHIPhysicalDevice>> devices = RHI::EnumeratePhysicalDevices();

    std::vector<PhysicalDeviceInfo> infos(devices.size());
    std::ranges::transform(devices,
                           infos.begin(),
                           [](const std::unique_ptr<RHIPhysicalDevice>& device) { return device->info; });
    return infos;
}

} // namespace vex
