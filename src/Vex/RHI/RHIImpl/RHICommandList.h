#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/RHI/DX12CommandList.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/RHI/VkCommandList.h>
#endif