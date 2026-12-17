#pragma once

#if VEX_DX12
#include <Vex/DX12/DX12TimestampQueryPool.h>
#elif VEX_VULKAN
#include <Vex/Vulkan/VkTimestampQueryPool.h>
#endif