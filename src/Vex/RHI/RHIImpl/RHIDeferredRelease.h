#pragma once

#if VEX_DX12
#include <Vex/RHI/DX12/DX12DeferredRelease.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkDeferredRelease.h>
#endif
