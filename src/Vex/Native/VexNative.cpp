#include "VexNative.h"

#include <Vex/Framework/Bindings.h>
#include <Vex/Framework/NativeAccess.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHIDescriptorPool.h>
#include <Vex/RHI/RHIPhysicalDevice.h>
#include <Vex/RHI/RHITexture.h>
#include <Vex/RHI/RHITextureView.h>

#if VEX_DX12
#include <Vex/RHI/DX12/DX12CommandList.h>
#include <Vex/RHI/DX12/DX12DescriptorPool.h>
#include <Vex/RHI/DX12/DX12RHI.h>
#elif VEX_VULKAN
#include <Vex/RHI/Vulkan/VkCommandList.h>
#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>
#include <Vex/RHI/Vulkan/VkRHI.h>
#include <Vex/RHI/Vulkan/VkTexture.h>
#include <Vex/RHI/Vulkan/VkTextureView.h>
#endif

namespace vex
{

#if VEX_DX12

ID3D12Device* GetNativeDevice(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).Impl().GetNativeDevice().Get();
}

ID3D12CommandQueue* GetNativeQueue(Graphics& graphics, QueueType queueType)
{
    return NativeAccess::GetRHI(graphics).Impl().GetNativeQueue(queueType).Get();
}

ID3D12GraphicsCommandList* GetNativeCommandList(CommandContext& ctx)
{
    return NativeAccess::GetCommandList(ctx).Impl().GetNativeCommandList().Get();
}

ID3D12DescriptorHeap* GetNativeDescriptorHeap(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).GetDescriptorPool().Impl().GetNativeDescriptorHeap().Get();
}

BindlessHandle AllocateBindlessDescriptor(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).GetDescriptorPool().AllocateStaticDescriptor(DescriptorType::Resource);
}

void FreeBindlessDescriptor(Graphics& graphics, BindlessHandle handle)
{
    NativeAccess::GetRHI(graphics).GetDescriptorPool().FreeStaticDescriptor(DescriptorType::Resource, handle);
}

D3D12_CPU_DESCRIPTOR_HANDLE GetNativeCPUDescriptor(Graphics& graphics, BindlessHandle handle)
{
    return NativeAccess::GetRHI(graphics).GetDescriptorPool().Impl().GetCPUDescriptor(handle);
}

D3D12_GPU_DESCRIPTOR_HANDLE GetNativeGPUDescriptor(Graphics& graphics, BindlessHandle handle)
{
    return NativeAccess::GetRHI(graphics).GetDescriptorPool().Impl().GetGPUDescriptor(handle);
}

#elif VEX_VULKAN

::vk::Instance GetNativeInstance(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).Impl().GetNativeInstance();
}

::vk::PhysicalDevice GetNativePhysicalDevice(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).Impl().GetNativePhysicalDevice();
}

u32 GetNativeApiVersion(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).GetPhysicalDevice().Impl().GetVulkanInstanceVersion();
}

::vk::Device GetNativeDevice(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).Impl().GetNativeDevice();
}

::vk::Queue GetNativeQueue(Graphics& graphics, QueueType queueType)
{
    return NativeAccess::GetRHI(graphics).Impl().GetCommandQueue(queueType).queue;
}

u32 GetNativeQueueFamily(Graphics& graphics, QueueType queueType)
{
    return NativeAccess::GetRHI(graphics).Impl().GetCommandQueue(queueType).family;
}

::vk::PipelineCache GetNativePipelineCache(Graphics& graphics)
{
    return NativeAccess::GetRHI(graphics).Impl().GetNativePSOCache();
}

::vk::CommandBuffer GetNativeCommandBuffer(CommandContext& ctx)
{
    return NativeAccess::GetCommandList(ctx).Impl().GetNativeCommandList();
}

::vk::ImageView GetNativeImageView(Graphics& graphics, const TextureBinding& binding)
{
    return NativeAccess::GetView(graphics,
                                 binding.texture,
                                 TextureViewDesc::Create(binding.texture.GetDesc(),
                                                         binding.subresource,
                                                         TextureUsage::ShaderRead,
                                                         binding.isSRGB,
                                                         binding.viewTypeOverride))
        .Impl()
        .GetNativeImageView();
}

#endif

} // namespace vex
