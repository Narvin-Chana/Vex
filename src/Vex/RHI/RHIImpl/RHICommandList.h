#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12CommandList.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkCommandList.h>
#endif