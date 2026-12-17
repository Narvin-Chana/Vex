#pragma once

#if VEX_DX12
#include <Vex/DX12/DX12DescriptorPool.h>
#elif VEX_VULKAN
#include <Vex/Vulkan/VkDescriptorPool.h>
#endif