#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12RHIFwd.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkRHIFwd.h>
#else
#error At least one GraphicsAPI must be valid!
#endif

namespace vex
{
class RHI;
class RHIAllocator;
class RHICommandList;
class RHICommandPool;
class RHIBuffer;
class RHITexture;
class RHIAccelerationStructure;
class RHIPhysicalDevice;
} // namespace vex
