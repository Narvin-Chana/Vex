#pragma once

#if VEX_DX12
#include <Vex/DX12/DX12Fence.h>
#elif VEX_VULKAN
#include <Vex/Vulkan/VkFence.h>
#endif