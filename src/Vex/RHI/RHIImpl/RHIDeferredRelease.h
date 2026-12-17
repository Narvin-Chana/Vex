#pragma once

#if VEX_DX12
#include <Vex/DX12/DX12DeferredRelease.h>
#elif VEX_VULKAN
#include <Vex/Vulkan/VkDeferredRelease.h>
#endif
