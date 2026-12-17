#include "VkScopedGPUEvent.h"

#include <Vex/RHI/Vulkan/VkCommandList.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

VkScopedGPUEvent::VkScopedGPUEvent(NonNullPtr<VkCommandList> commandList,
                                   bool emit,
                                   const char* label,
                                   std::array<float, 3> color)
    : RHIScopedGPUEventBase(*commandList, label, color)
{
    emitMarker = emit;
    if (emitMarker)
    {
        std::array<float, 4> fullColor{ color[0], color[1], color[2], 1 };
        commandList->GetNativeCommandList().beginDebugUtilsLabelEXT(::vk::DebugUtilsLabelEXT{
            .pLabelName = label,
            .color = fullColor,
        });
    }
}

VkScopedGPUEvent::~VkScopedGPUEvent()
{
    if (emitMarker)
    {
        commandList->Impl().GetNativeCommandList().endDebugUtilsLabelEXT();
    }
}

} // namespace vex::vk
