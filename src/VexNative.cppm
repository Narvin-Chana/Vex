module;
#include <Vex/Native/VexNative.h>
export module Vex.Native;

export namespace vex
{

using vex::GetNativeDevice;
using vex::GetNativeQueue;

#if VEX_DX12

using vex::AllocateBindlessDescriptor;
using vex::FreeBindlessDescriptor;
using vex::GetNativeCommandList;
using vex::GetNativeCPUDescriptor;
using vex::GetNativeDescriptorHeap;
using vex::GetNativeGPUDescriptor;

namespace dx12
{
using dx12::DXGIToTextureFormat;
using dx12::TextureFormatToDXGI;
} // namespace dx12

#elif VEX_VULKAN

using vex::GetNativeApiVersion;
using vex::GetNativeCommandBuffer;
using vex::GetNativeImageView;
using vex::GetNativeInstance;
using vex::GetNativePhysicalDevice;
using vex::GetNativePipelineCache;
using vex::GetNativeQueueFamily;

namespace vk
{
using vk::TextureFormatToVulkan;
using vk::VulkanToTextureFormat;
} // namespace vk

#endif

} // namespace vex
