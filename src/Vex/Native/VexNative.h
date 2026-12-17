#pragma once

// Access to the native objects which Vex creates and records into, for interop with other libraries. The functions
// available depend on the backend Vex was built with.

#include <Vex/Core/QueueType.h>
#include <Vex/Core/Resource.h>
#include <Vex/Core/Types.h>

#if VEX_DX12
#include <Vex/RHI/DX12/DX12Formats.h>
#include <Vex/RHI/DX12/DX12Headers.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkFormats.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>
#endif

namespace vex
{

class CommandContext;
class Graphics;
struct TextureBinding;

#if VEX_DX12

ID3D12Device* GetNativeDevice(Graphics& graphics);
ID3D12CommandQueue* GetNativeQueue(Graphics& graphics, QueueType queueType);
ID3D12GraphicsCommandList* GetNativeCommandList(CommandContext& ctx);

// The shader visible CBV/SRV/UAV heap which Vex's bindless handles index into.
ID3D12DescriptorHeap* GetNativeDescriptorHeap(Graphics& graphics);

// Reserves a slot in the descriptor heap, to be freed with FreeBindlessDescriptor.
BindlessHandle AllocateBindlessDescriptor(Graphics& graphics);
void FreeBindlessDescriptor(Graphics& graphics, BindlessHandle handle);

D3D12_CPU_DESCRIPTOR_HANDLE GetNativeCPUDescriptor(Graphics& graphics, BindlessHandle handle);
D3D12_GPU_DESCRIPTOR_HANDLE GetNativeGPUDescriptor(Graphics& graphics, BindlessHandle handle);

#elif VEX_VULKAN

::vk::Instance GetNativeInstance(Graphics& graphics);
::vk::PhysicalDevice GetNativePhysicalDevice(Graphics& graphics);
u32 GetNativeApiVersion(Graphics& graphics);
::vk::Device GetNativeDevice(Graphics& graphics);
::vk::Queue GetNativeQueue(Graphics& graphics, QueueType queueType);
u32 GetNativeQueueFamily(Graphics& graphics, QueueType queueType);
::vk::PipelineCache GetNativePipelineCache(Graphics& graphics);
::vk::CommandBuffer GetNativeCommandBuffer(CommandContext& ctx);

// The image view used to read the binding in a shader. The texture is in VK_IMAGE_LAYOUT_GENERAL when read.
::vk::ImageView GetNativeImageView(Graphics& graphics, const TextureBinding& binding);

#endif

} // namespace vex
