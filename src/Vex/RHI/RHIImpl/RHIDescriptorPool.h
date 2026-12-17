#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/RHI/DX12DescriptorPool.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/RHI/VkDescriptorPool.h>
#endif