#pragma once

#if VEX_DX12
#include <Vex/DX12/DX12Allocator.h>
#elif VEX_VULKAN
#include <Vex/Vulkan/VkAllocator.h>
#endif