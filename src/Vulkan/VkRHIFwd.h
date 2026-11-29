#pragma once

#include <Vex/Types.h>

namespace vex::vk
{

class VkAllocator;
class VkCommandList;
class VkCommandPool;
class VkDescriptorPool;
class VkGraphicsPipelineState;
class VkMeshGraphicsPipelineState;
class VkComputePipelineState;
class VkRayTracingPipelineState;
class VkSwapChain;
class VkResourceLayout;
class VkTexture;
class VkBuffer;
class VkRHI;
class VkFence;
class VkTimestampQueryPool;
class VkScopedGPUEvent;
class VkAccelerationStructure;
class VkFeatureChecker;
class VkPhysicalDevice;
class VkDeferredRelease;

} // namespace vex::vk

namespace vex
{

// Vulkan limit is a minimum of 128, but could be potentially more depending on the device.
// No matter the size, we cannot go higher than 256, as this is the max that DX12 allows for.
// TODO(https://trello.com/c/pJjvtq7N): Implement VK_EXT_descriptor_heap to increase push constants size and align
// Vulkan better with DX12.
inline constexpr u64 GMaxTheoreticalLocalConstantsByteSize = 256;

using RHIAllocator = vk::VkAllocator;
using RHICommandList = vk::VkCommandList;
using RHICommandPool = vk::VkCommandPool;
using RHIDescriptorPool = vk::VkDescriptorPool;
using RHIGraphicsPipelineState = vk::VkGraphicsPipelineState;
using RHIMeshGraphicsPipelineState = vk::VkMeshGraphicsPipelineState;
using RHIComputePipelineState = vk::VkComputePipelineState;
using RHIRayTracingPipelineState = vk::VkRayTracingPipelineState;
using RHISwapChain = vk::VkSwapChain;
using RHIResourceLayout = vk::VkResourceLayout;
using RHITexture = vk::VkTexture;
using RHIBuffer = vk::VkBuffer;
using RHI = vk::VkRHI;
using RHIFence = vk::VkFence;
using RHIScopedGPUEvent = vk::VkScopedGPUEvent;
using RHITimestampQueryPool = vk::VkTimestampQueryPool;
using RHIAccelerationStructure = vk::VkAccelerationStructure;
using RHIFeatureChecker = vk::VkFeatureChecker;
using RHIPhysicalDevice = vk::VkPhysicalDevice;
using RHIDeferredRelease = vk::VkDeferredRelease;

} // namespace vex