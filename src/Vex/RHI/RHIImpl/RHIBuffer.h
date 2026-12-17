#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12Buffer.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkBuffer.h>
#endif