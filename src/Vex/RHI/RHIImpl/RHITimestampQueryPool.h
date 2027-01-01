#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12TimestampQueryPool.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkTimestampQueryPool.h>
#endif