#include "RHI.h"

#include <algorithm>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Synchronization.h>

#include <Vex/RHI/RHIFence.h>
#include <Vex/RHI/RHIPhysicalDevice.h>

namespace vex
{

namespace RHI_Internal
{
static bool GRHIExists = false;
} // namespace RHI_Internal

RHI::RHI(const CreateRHIDesc& desc)
    : settings{ desc.creation, desc.runtime }
    , staticSamplers{ desc.staticSamplers }
    , descriptorPoolSize{ desc.descriptorPoolSize }
{
    VEX_CHECK(desc.creation.allocatorPageSize > 0, "The resource allocator's page size must be larger than 0.");
}

RHI::~RHI()
{
    RHI_Internal::GRHIExists = false;
}

std::unique_ptr<RHI> CreateRHI(const CreateRHIDesc& desc)
{
    VEX_CHECK(!RHI_Internal::GRHIExists, "Only one RHI can exist at a time.");
    RHI_Internal::GRHIExists = true;

    std::unique_ptr<RHI> rhi = RHI::CreateBackend(desc);

    std::vector<std::unique_ptr<RHIPhysicalDevice>> physicalDevices = rhi->EnumeratePhysicalDevices();
    if (physicalDevices.empty())
    {
        VEX_LOG(Fatal,
                "The underlying graphics API was unable to find at least one physical device. Most likely due to not "
                "having Vex required features (see Vex documentation for required features)");
    }

    std::unique_ptr<RHIPhysicalDevice> physicalDevice;
    if (desc.specifiedDevice)
    {
        auto it = std::ranges::find_if(physicalDevices,
                                       [&](const std::unique_ptr<RHIPhysicalDevice>& device)
                                       { return device->info == *desc.specifiedDevice; });
        if (it != physicalDevices.end())
        {
            physicalDevice = std::move(*it);
        }
        else
        {
            VEX_LOG(Fatal,
                    "Provided device to graphics was not found internally. The device specified should be valid when "
                    "creating the Graphics.");
        }
    }

    if (!physicalDevice)
    {
        // Obtain the best physical device.
        std::ranges::sort(physicalDevices, [](const auto& l, const auto& r) { return *l > *r; });

        physicalDevice = std::move(physicalDevices[0]);
    }

#if !VEX_SHIPPING
    physicalDevice->DumpPhysicalDeviceInfo();
#endif

    rhi->InitDevice(std::move(physicalDevice));

    return rhi;
}

void RHI::WaitForTokenOnCPU(const SyncToken& syncToken)
{
    fences[syncToken.queueType]->WaitOnCPU(syncToken.value);
}

bool RHI::IsTokenComplete(const SyncToken& syncToken) const
{
    return fences[syncToken.queueType]->GetValue() >= syncToken.value;
}

std::array<SyncToken, QueueTypes::Count> RHI::GetMostRecentSyncTokenPerQueue() const
{
    std::array<SyncToken, QueueTypes::Count> highestSyncTokens;

    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        highestSyncTokens[i] = { static_cast<QueueType>(i),
                                 (fences[i]->nextSignalValue != 0) * (fences[i]->nextSignalValue - 1) };
    }

    return highestSyncTokens;
}

} // namespace vex
