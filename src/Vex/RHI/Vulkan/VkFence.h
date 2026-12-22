#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFence.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkGPUContext;

class VkFence final : public RHIFenceBase
{
public:
    VkFence(::vk::Device device);
    virtual u64 GetValue() const override;
    virtual void WaitOnCPU(u64 value) const override;
    virtual void SignalOnCPU(u64 value) override;

    ::vk::UniqueSemaphore timelineSemaphore;

private:
    ::vk::Device device;
};

} // namespace vex::vk