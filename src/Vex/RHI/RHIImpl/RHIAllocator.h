#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12Allocator.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkAllocator.h>
#endif