#pragma once

#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

VKAPI_ATTR VkBool32 VKAPI_CALL debugCallback(::vk::DebugUtilsMessageSeverityFlagBitsEXT messageSeverity,
                                             ::vk::DebugUtilsMessageTypeFlagsEXT messageType,
                                             const ::vk::DebugUtilsMessengerCallbackDataEXT* pCallbackData,
                                             void* pUserData);

// Only pass Vk types
template <class T>
void SetDebugName(const VkGPUContext& ctx, const T& object, const char* name)
{
    if (!ctx.settings->creation.enableNamedGPUResources || !VULKAN_HPP_DEFAULT_DISPATCHER.vkSetDebugUtilsObjectNameEXT)
    {
        return;
    }

    ::vk::DebugUtilsObjectNameInfoEXT debugNameInfo{
        .objectType = T::objectType,
        .objectHandle = reinterpret_cast<uint64_t>(typename T::NativeType(object)),
        .pObjectName = name,
    };
    VEX_VK_CHECK << ctx.device->setDebugUtilsObjectNameEXT(debugNameInfo);
}

} // namespace vex::vk