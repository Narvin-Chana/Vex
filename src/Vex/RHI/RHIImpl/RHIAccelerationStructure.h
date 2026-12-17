#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/RHI/DX12AccelerationStructure.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/RHI/VkAccelerationStructure.h>
#endif