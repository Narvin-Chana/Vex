#pragma once

#if VEX_DX12
#include <Vex/DX12/DX12ScopedGPUEvent.h>
#elif VEX_VULKAN
#include <Vex/Vulkan/VkScopedGPUEvent.h>
#endif