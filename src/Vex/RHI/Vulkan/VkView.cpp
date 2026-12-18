#include "VkView.h"

#include <Vex/RHI/RHIDescriptorPool.h>

#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkDescriptorPool.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkFormats.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkTexture.h>

namespace vex::vk
{

namespace View_Internal
{

static ::vk::ImageViewType TextureTypeToVulkan(TextureViewType type)
{
    switch (type)
    {
    case TextureViewType::Texture2D:
        return ::vk::ImageViewType::e2D;
        break;
    case TextureViewType::Texture2DArray:
        return ::vk::ImageViewType::e2DArray;
        break;
    case TextureViewType::TextureCube:
        return ::vk::ImageViewType::eCube;
        break;
    case TextureViewType::TextureCubeArray:
        return ::vk::ImageViewType::eCubeArray;
        break;
    case TextureViewType::Texture3D:
        return ::vk::ImageViewType::e3D;
        break;
    default:
        VEX_ASSERT(false);
    }
    std::unreachable();
}

static ::vk::ImageUsageFlags GetImageUsageFromView(const TextureViewDesc& view)
{
    switch (view.usage)
    {
    case TextureUsage::ShaderRead:
        return ::vk::ImageUsageFlagBits::eSampled;
    case TextureUsage::ShaderReadWrite:
        return ::vk::ImageUsageFlagBits::eStorage;
    case TextureUsage::RenderTarget:
        return ::vk::ImageUsageFlagBits::eColorAttachment;
    case TextureUsage::DepthStencil:
        return ::vk::ImageUsageFlagBits::eDepthStencilAttachment;
    default:
        VEX_ASSERT(false, "Invalid view usage: {}", view.usage);
        std::unreachable();
    }
}

static ::vk::ImageViewType GetVkImageViewType(const TextureViewDesc& view)
{
    // 3D render targets are bound as a 2D array over the depth slices (D3D12: TEXTURE3D RTV with a W range).
    if (view.viewType == TextureViewType::Texture3D && view.usage == TextureUsage::RenderTarget)
        return ::vk::ImageViewType::e2DArray;
    return TextureTypeToVulkan(view.viewType);
}

} // namespace View_Internal

VkView::VkView(NonNullPtr<VkGPUContext> ctx, VkTexture& texture, const TextureViewDesc& desc)
{
    using namespace View_Internal;

    const TextureDesc& textureDesc = texture.GetDesc();
    const TextureSubresource& subresource = desc.subresource;
    const bool isShaderView = desc.usage == TextureUsage::ShaderRead || desc.usage == TextureUsage::ShaderReadWrite;

    ::vk::ImageAspectFlags aspectFlags;
    if (isShaderView)
    {
        aspectFlags = VkTextureUtil::BindingAspectToVkAspectFlags(subresource.GetSingleAspect(textureDesc));
    }
    else
    {
        const Flags<TextureAspect> aspects = subresource.GetAspect(textureDesc);
        if (aspects & TextureAspect::Color)
            aspectFlags |= ::vk::ImageAspectFlagBits::eColor;
        if (aspects & TextureAspect::Depth)
            aspectFlags |= ::vk::ImageAspectFlagBits::eDepth;
        if (aspects & TextureAspect::Stencil)
            aspectFlags |= ::vk::ImageAspectFlagBits::eStencil;
    }

    ::vk::ImageViewUsageCreateInfo viewUsageInfo{ .usage = GetImageUsageFromView(desc) };
    const ::vk::ImageViewCreateInfo viewCreate{
        .pNext = &viewUsageInfo,
        .image = texture.GetNativeTexture(),
        .viewType = GetVkImageViewType(desc),
        .format = TextureFormatToVulkan(desc.format, desc.isSRGB),
        .subresourceRange = {
            .aspectMask = aspectFlags,
            .baseMipLevel = subresource.startMip,
            .levelCount = subresource.GetMipCount(textureDesc),
            .baseArrayLayer = subresource.startSlice,
            .layerCount = subresource.GetSliceCount(textureDesc),
        },
    };
    imageView = VEX_VK_CHECK <<= ctx->device->createImageViewUnique(viewCreate);

    if (isShaderView)
    {
        AllocateBindlessHandle(*ctx->descriptorPool);
        ctx->descriptorPool->Impl().GetBindlessSet().UpdateDescriptor(
            bindlessHandle,
            ::vk::DescriptorImageInfo{ .sampler = nullptr,
                                       .imageView = *imageView,
                                       .imageLayout = ::vk::ImageLayout::eGeneral },
            desc.usage == TextureUsage::ShaderReadWrite);
    }
}

VkView::VkView(NonNullPtr<VkGPUContext> ctx, VkBuffer& buffer, const BufferViewDesc& desc)
{
    AllocateBindlessHandle(*ctx->descriptorPool);
    ctx->descriptorPool->Impl().GetBindlessSet().UpdateDescriptor(
        bindlessHandle,
        desc.usage == BufferBindingUsage::UniformBuffer ? ::vk::DescriptorType::eUniformBuffer
                                                        : ::vk::DescriptorType::eStorageBuffer,
        ::vk::DescriptorBufferInfo{
            .buffer = buffer.GetNativeBuffer(),
            .offset = desc.region.byteOffset,
            .range = desc.region.GetByteSize(buffer.GetDesc()),
        });
}

} // namespace vex::vk
