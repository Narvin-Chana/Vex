#pragma once

#include <array>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIScopedGPUEvent.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

class VkCommandList;

class VkScopedGPUEvent final : public RHIScopedGPUEventBase
{
public:
    VkScopedGPUEvent(NonNullPtr<VkCommandList> commandList, bool emit, const char* label, std::array<float, 3> color);
    VkScopedGPUEvent(VkScopedGPUEvent&&) = default;
    VkScopedGPUEvent& operator=(VkScopedGPUEvent&&) = default;
    ~VkScopedGPUEvent();
};

} // namespace vex::vk