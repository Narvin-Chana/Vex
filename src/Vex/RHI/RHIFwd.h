#pragma once

#include <Vex/Core/Types.h>

namespace vex
{

// DX12 always has a root constants limit of 256 bytes. Vulkan's minimum is 128 and depends on the device, but we cannot
// go higher than the max that DX12 allows for.
// TODO(https://trello.com/c/pJjvtq7N): Implement VK_EXT_descriptor_heap to increase push constants size and align
// Vulkan better with DX12.
inline constexpr u64 GMaxTheoreticalLocalConstantsByteSize = 256;

class RHI;
class RHIAccelerationStructure;
class RHIAllocator;
class RHIBuffer;
class RHICommandList;
class RHICommandPool;
class RHIComputePipelineState;
class RHIDescriptorPool;
class RHIFence;
class RHIGraphicsPipelineState;
class RHIObject;
class RHIPhysicalDevice;
class RHIRayTracingPipelineState;
class RHIResourceLayout;
class RHIScopedGPUEvent;
class RHISwapChain;
class RHITexture;
class RHITimestampQueryPool;

} // namespace vex
