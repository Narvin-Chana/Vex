#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12ScopedGPUEvent.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkScopedGPUEvent.h>
#endif