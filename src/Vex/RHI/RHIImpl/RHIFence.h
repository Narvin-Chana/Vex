#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/RHI/DX12Fence.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/RHI/VkFence.h>
#endif