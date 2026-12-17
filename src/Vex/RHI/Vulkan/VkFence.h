#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFence.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkGPUContext;

class VkFence final : public RHIFence
{
public:
    VkFence(::vk::Device device);

    ::vk::UniqueSemaphore timelineSemaphore;

    ::vk::Device device;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIFence>
{
    using Type = vk::VkFence;
};
