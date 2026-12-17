#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/RHI/DX12TimestampQueryPool.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/RHI/VkTimestampQueryPool.h>
#endif