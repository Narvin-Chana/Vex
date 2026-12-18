#include "VkCommandList.h"

#include <algorithm>
#include <ranges>

#include <Vex/Core/DrawHelpers.h>
#include <Vex/Core/RayTracing.h>
#include <Vex/Core/Utility/Algorithms.h>
#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIPhysicalDevice.h>

#include <Vex/RHI/Vulkan/VkAccelerationStructure.h>
#include <Vex/RHI/Vulkan/VkBarrier.h>
#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkDescriptorPool.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkGraphicsPipeline.h>
#include <Vex/RHI/Vulkan/VkPipelineState.h>
#include <Vex/RHI/Vulkan/VkResourceLayout.h>
#include <Vex/RHI/Vulkan/VkTexture.h>
#include <Vex/RHI/Vulkan/VkTimestampQueryPool.h>
#include <Vex/RHI/Vulkan/VkView.h>

namespace vex::vk
{

namespace CommandList_Internal
{

static std::vector<::vk::BufferImageCopy> GetBufferImageCopyFromBufferToImageDescriptions(
    const RHITexture& texture, Span<const BufferTextureCopyDesc> descriptions)
{
    std::vector<::vk::BufferImageCopy> regions;
    regions.reserve(descriptions.size());
    for (const auto& [bufferRegion, textureRegion] : descriptions)
    {
        float pixelByteSize = TextureUtil::GetPixelByteSizeFromFormat(
            TextureUtil::GetCopyFormat(texture.GetDesc().format,
                                       textureRegion.subresource.GetSingleAspect(texture.GetDesc())));

        u32 alignedRowPitch = static_cast<u32>(ByteUtil::AlignUp<u64>(
            textureRegion.extent.GetWidth(texture.GetDesc(), textureRegion.subresource.startMip) * pixelByteSize,
            TextureUtil::RowPitchAlignment));

        TextureAspect aspect = textureRegion.subresource.GetSingleAspect(texture.GetDesc());

        u32 startLayer = textureRegion.subresource.startSlice;
        u32 layerCount = textureRegion.subresource.GetSliceCount(texture.GetDesc());

        regions.push_back(::vk::BufferImageCopy{
            .bufferOffset = bufferRegion.byteOffset,
            // Buffer row length is in pixels.
            .bufferRowLength = static_cast<u32>(alignedRowPitch / pixelByteSize),
            .bufferImageHeight = 0,
            .imageSubresource =
                ::vk::ImageSubresourceLayers{
                    .aspectMask = VkTextureUtil::BindingAspectToVkAspectFlags(aspect),
                    .mipLevel = textureRegion.subresource.startMip,
                    .baseArrayLayer = startLayer,
                    .layerCount = layerCount,
                },
            .imageOffset = ::vk::Offset3D(textureRegion.offset.x, textureRegion.offset.y, textureRegion.offset.z),
            .imageExtent = {
                textureRegion.extent.GetWidth(texture.GetDesc(), textureRegion.subresource.startMip),
                textureRegion.extent.GetHeight(texture.GetDesc(), textureRegion.subresource.startMip),
                textureRegion.extent.GetDepth(texture.GetDesc(), textureRegion.subresource.startMip),
            } });
    }

    return regions;
}

} // namespace CommandList_Internal

VkCommandList::VkCommandList(NonNullPtr<VkGPUContext> ctx,
                             ::vk::UniqueCommandPool&& commandPool,
                             ::vk::UniqueCommandBuffer&& commandBuffer,
                             QueueType type)
    : RHICommandList{ type }
    , ctx{ ctx }
    , commandPool{ std::move(commandPool) }
    , commandBuffer{ std::move(commandBuffer) }
{
}

} // namespace vex::vk

namespace vex
{

void RHICommandList::BeginRecording()
{
    auto& self = Impl();
    emitGPUScopedEvents =
        self.ctx->settings->runtime.emitGPUScopedEvents && VULKAN_HPP_DEFAULT_DISPATCHER.vkCmdBeginDebugUtilsLabelEXT;
    VEX_VK_CHECK << self.commandBuffer->reset();

    constexpr ::vk::CommandBufferBeginInfo beginInfo{};
    VEX_VK_CHECK << self.commandBuffer->begin(beginInfo);
    InvalidatePipelineState();
}

void RHICommandList::EndRecording()
{
    auto& self = Impl();
    VEX_VK_CHECK << self.commandBuffer->end();
}

void RHICommandList::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
{
    auto& self = Impl();
    // Manipulation to match behavior of DX12 and other APIs (this allows for hlsl shader code to work the same across
    // different apis).
    // This consists of moving the (x=0, y=0) point from the bottom-left (vk convention) to the top-left (dx, metal and
    // console convention).
    self.cachedViewport = {
        .x = x,
        .y = y + height,
        .width = width,
        .height = -height,
        .minDepth = minDepth,
        .maxDepth = maxDepth,
    };
}

void RHICommandList::SetScissor(i32 x, i32 y, u32 width, u32 height)
{
    auto& self = Impl();
    self.cachedScissor = {
        .offset = { .x = x, .y = y },
        .extent = { .width = width, .height = height },
    };
}

void RHICommandList::SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState)
{
    auto& self = Impl();
    const ::vk::Pipeline pipeline = *graphicsPipelineState.Impl().graphicsPipeline;
    if (pipeline == self.boundGraphicsPipeline)
    {
        return;
    }
    self.commandBuffer->bindPipeline(::vk::PipelineBindPoint::eGraphics, pipeline);
    self.boundGraphicsPipeline = pipeline;
}

void RHICommandList::SetPipelineState(const RHIComputePipelineState& computePipelineState)
{
    auto& self = Impl();
    const ::vk::Pipeline pipeline = *computePipelineState.Impl().computePipeline;
    if (pipeline == self.boundComputePipeline)
    {
        return;
    }
    self.commandBuffer->bindPipeline(::vk::PipelineBindPoint::eCompute, pipeline);
    self.boundComputePipeline = pipeline;
}

void RHICommandList::SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    auto& self = Impl();
    const ::vk::Pipeline pipeline = *rayTracingPipelineState.Impl().rtPipeline;
    if (pipeline == self.boundRayTracingPipeline)
    {
        return;
    }
    self.commandBuffer->bindPipeline(::vk::PipelineBindPoint::eRayTracingKHR, pipeline);
    self.boundRayTracingPipeline = pipeline;
}

void RHICommandList::InvalidatePipelineState()
{
    auto& self = Impl();
    self.boundGraphicsPipeline = nullptr;
    self.boundComputePipeline = nullptr;
    self.boundRayTracingPipeline = nullptr;
}

void RHICommandList::SetLayout([[maybe_unused]] CommandListBindPoint bindPoint, RHIResourceLayout& layout)
{
    auto& self = Impl();
    self.currentPipelineLayout = layout.Impl().GetPipelineLayout();
}

void RHICommandList::SetConstants([[maybe_unused]] CommandListBindPoint bindPoint, Span<const byte> constants)
{
    auto& self = Impl();
    VEX_CHECK(self.currentPipelineLayout.has_value(), "Must call SetLayout before set constants.");
    if (constants.empty())
    {
        return;
    }
    self.commandBuffer->pushConstants(*self.currentPipelineLayout,
                                      vk::VkResourceLayout::GetPushConstantStageFlags(),
                                      0,
                                      constants.size(),
                                      constants.data());
}

void RHICommandList::SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& resourceLayout)
{
    auto& self = Impl();
    const std::array descriptorSets{ *descriptorPool.Impl().GetBindlessSet().descriptorSet,
                                     resourceLayout.Impl().GetStaticSamplerDescriptorSet() };
    switch (type)
    {
    case QueueTypes::Graphics:
        self.commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eGraphics,
                                               resourceLayout.Impl().GetPipelineLayout(),
                                               0,
                                               descriptorSets.size(),
                                               descriptorSets.data(),
                                               0,
                                               nullptr);
    case QueueTypes::Compute:
        self.commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eCompute,
                                               resourceLayout.Impl().GetPipelineLayout(),
                                               0,
                                               descriptorSets.size(),
                                               descriptorSets.data(),
                                               0,
                                               nullptr);
        self.commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eRayTracingKHR,
                                               resourceLayout.Impl().GetPipelineLayout(),
                                               0,
                                               descriptorSets.size(),
                                               descriptorSets.data(),
                                               0,
                                               nullptr);
        break;
    default:
        VEX_ASSERT(false, "Operation not supported on this queue type");
        break;
    }
}

void RHICommandList::SetInputAssembly(InputAssembly inputAssembly)
{
    auto& self = Impl();
    self.commandBuffer->setPrimitiveRestartEnable(inputAssembly.primitiveRestartEnabled);
    self.commandBuffer->setPrimitiveTopology(
        vk::GraphicsPiplineUtils::InputTopologyToVkTopology(inputAssembly.topology));
}

void RHICommandList::SetBlendConstants(std::array<float, 4> colorBlendConstants)
{
    auto& self = Impl();
    self.commandBuffer->setBlendConstants(colorBlendConstants.data());
}

void RHICommandList::SetStencilReference(u8 frontStencilReference, u8 backStencilReference)
{
    auto& self = Impl();
    if (frontStencilReference == backStencilReference)
    {
        self.commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eFrontAndBack, frontStencilReference);
        return;
    }

    self.commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eFront, frontStencilReference);
    self.commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eBack, backStencilReference);
}

void RHICommandList::SetDepthBounds(float minDepthBounds, float maxDepthBounds)
{
    auto& self = Impl();
    self.commandBuffer->setDepthBounds(minDepthBounds, maxDepthBounds);
}

TextureState RHICommandList::GetClearTextureBarrierState(const TextureDesc& desc,
                                                         Span<const TextureClearRect> clearRects)
{
    if (clearRects.empty())
    {
        return { BarrierSync::Copy, BarrierAccess::CopyDest, TextureLayout::CopyDest };
    }
    const bool isDS = desc.usage & TextureUsage::DepthStencil;
    return {
        isDS ? BarrierSync::DepthStencil : BarrierSync::RenderTarget,
        isDS ? BarrierAccess::DepthStencilReadWrite : BarrierAccess::RenderTarget,
        isDS ? TextureLayout::DepthStencilWrite : TextureLayout::RenderTarget,
    };
}

void RHICommandList::ClearTexture(RHITexture& texture,
                                  const TextureSubresource& subresource,
                                  TextureUsage usage,
                                  Span<const NonNullPtr<RHIView>> mipViews,
                                  const TextureClearValue& clearValue,
                                  Span<const TextureClearRect> clearRects)
{
    auto& self = Impl();
    const Flags<TextureAspect> clearAspect = subresource.GetAspect(texture.GetDesc());

    ::vk::ImageAspectFlags aspect;
    if (clearAspect & TextureAspect::Color)
        aspect |= ::vk::ImageAspectFlagBits::eColor;
    if (clearAspect & TextureAspect::Depth)
        aspect |= ::vk::ImageAspectFlagBits::eDepth;
    if (clearAspect & TextureAspect::Stencil)
        aspect |= ::vk::ImageAspectFlagBits::eStencil;

    const ::vk::ImageSubresourceRange ranges{
        .aspectMask = aspect,
        .baseMipLevel = subresource.startMip,
        .levelCount = subresource.GetMipCount(texture.GetDesc()),
        .baseArrayLayer = subresource.startSlice,
        .layerCount = subresource.GetSliceCount(texture.GetDesc()),
    };

    const bool isDepthStencilClear =
        usage == TextureUsage::DepthStencil && clearAspect & (TextureAspect::Depth | TextureAspect::Stencil);

    if (clearRects.empty())
    {
        if (isDepthStencilClear)
        {
            ::vk::ClearDepthStencilValue clearVal{
                .depth = clearValue.depth,
                .stencil = clearValue.stencil,
            };
            self.commandBuffer->clearDepthStencilImage(texture.Impl().GetNativeTexture(),
                                                       ::vk::ImageLayout::eGeneral,
                                                       &clearVal,
                                                       1,
                                                       &ranges);
        }
        else
        {
            ::vk::ClearColorValue clearVal{ .float32 = clearValue.color };
            self.commandBuffer->clearColorImage(texture.Impl().GetNativeTexture(),
                                                ::vk::ImageLayout::eGeneral,
                                                &clearVal,
                                                1,
                                                &ranges);
        }
    }
    else
    {
        // Validation guarantees rects imply a single mip (startMip).
        const u16 startMip = subresource.startMip;
        const TextureDesc& desc = texture.GetDesc();
        const bool is3D = desc.type == TextureType::Texture3D;
        TextureSubresource viewSubresource{
            .startMip = startMip,
            .mipCount = 1,
            .startSlice = is3D ? 0u : subresource.startSlice,
            .sliceCount = is3D ? std::get<2>(TextureUtil::GetMipSize(desc, startMip)) : subresource.GetSliceCount(desc),
        };

        RHIDrawResources resources;

        std::vector<::vk::ClearRect> rects;
        for (const TextureClearRect& rect : clearRects)
        {
            rects.push_back({
                .rect =
                    ::vk::Rect2D{
                        .offset = ::vk::Offset2D{ .x = rect.offsetX, .y = rect.offsetY },
                        .extent = ::vk::Extent2D{ .width = rect.GetExtentX(texture.GetDesc(), startMip),
                                                  .height = rect.GetExtentY(texture.GetDesc(), startMip) },
                    },
                .baseArrayLayer = 0,
                .layerCount = viewSubresource.sliceCount,
            });
        }

        ::vk::ClearAttachment clearAttachment{};
        clearAttachment.aspectMask = aspect;

        if (isDepthStencilClear)
        {
            resources.depthStencil = RHIDepthStencilView{
                .texture = texture,
                .view = TextureViewDesc::Create(desc, viewSubresource, TextureUsage::DepthStencil),
                .rhiView = mipViews[0],
            };
            clearAttachment.clearValue.depthStencil = ::vk::ClearDepthStencilValue{
                .depth = clearValue.depth,
                .stencil = clearValue.stencil,
            };
        }
        else
        {
            resources.renderTargets.push_back(RHIRenderTargetView{
                .texture = texture,
                .view = TextureViewDesc::Create(desc, viewSubresource, TextureUsage::RenderTarget),
                .rhiView = mipViews[0],
            });
            clearAttachment.clearValue.color = ::vk::ClearColorValue{ .float32 = clearValue.color };
        }

        BeginRendering(resources);
        self.commandBuffer->clearAttachments(1, &clearAttachment, rects.size(), rects.data());
        EndRendering();
    }
}

void RHICommandList::EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                                  Span<const RHITextureBarrier> textureBarriers,
                                  Span<const GlobalBarrier> globalBarriers)
{
    auto& self = Impl();
    ::vk::PipelineStageFlags2 srcSyncMask;
    ::vk::PipelineStageFlags2 dstSyncMask;
    ::vk::AccessFlags2 srcAccessMask;
    ::vk::AccessFlags2 dstAccessMask;

    self.scratchImageBarriers.clear();
    self.scratchImageBarriers.reserve(textureBarriers.size());

    for (const auto& tb : textureBarriers)
    {
        const TextureDesc& desc = tb.texture->GetDesc();
        // Unified Image Layouts allows us to only consider a few image transitions.
        // We only need to emit an image barrier when: eUndefined<->eGeneral<->ePresentSrcKHR
        const bool isFullResource = tb.subresource.IsFullResource(desc);
        const ::vk::ImageLayout oldLayout = vk::TextureLayoutToVulkan(tb.srcLayout);
        const ::vk::ImageLayout newLayout = vk::TextureLayoutToVulkan(tb.dstLayout);
        const bool needsLayoutTransition = oldLayout != newLayout;

        if (!isFullResource || needsLayoutTransition)
        {
            ::vk::ImageMemoryBarrier2 ib;
            ib.srcStageMask = (tb.texture->Impl().IsBackBufferTexture() && oldLayout == ::vk::ImageLayout::eUndefined)
                                  ? ::vk::PipelineStageFlagBits2::eColorAttachmentOutput
                                  : vk::BarrierSyncToVulkan(tb.barrier.srcSync);
            ib.dstStageMask = vk::BarrierSyncToVulkan(tb.barrier.dstSync);
            ib.srcAccessMask = vk::BarrierAccessToVulkan(tb.barrier.srcAccess);
            ib.dstAccessMask = vk::BarrierAccessToVulkan(tb.barrier.dstAccess);
            ib.oldLayout = oldLayout;
            ib.newLayout = newLayout;
            ib.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            ib.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            ib.image = tb.texture->Impl().GetNativeTexture();
            ib.subresourceRange = {
                .aspectMask = vk::VkTextureUtil::GetFormatAspectFlags(desc.format),
                .baseMipLevel = tb.subresource.startMip,
                .levelCount = tb.subresource.GetMipCount(desc),
                .baseArrayLayer = tb.subresource.startSlice,
                .layerCount = tb.subresource.GetSliceCount(desc),
            };
            self.scratchImageBarriers.push_back(std::move(ib));
        }
        else
        {
            // UIL fast path: no layout transition, just fold into memory barrier.
            srcSyncMask |= vk::BarrierSyncToVulkan(tb.barrier.srcSync);
            dstSyncMask |= vk::BarrierSyncToVulkan(tb.barrier.dstSync);
            srcAccessMask |= vk::BarrierAccessToVulkan(tb.barrier.srcAccess);
            dstAccessMask |= vk::BarrierAccessToVulkan(tb.barrier.dstAccess);
        }
    }

    // Buffers and global barriers always fold into memory barrier.
    for (const auto& bb : bufferBarriers)
    {
        srcSyncMask |= vk::BarrierSyncToVulkan(bb.barrier.srcSync);
        dstSyncMask |= vk::BarrierSyncToVulkan(bb.barrier.dstSync);
        srcAccessMask |= vk::BarrierAccessToVulkan(bb.barrier.srcAccess);
        dstAccessMask |= vk::BarrierAccessToVulkan(bb.barrier.dstAccess);
    }
    for (const auto& gb : globalBarriers)
    {
        srcSyncMask |= vk::BarrierSyncToVulkan(gb.srcSync);
        dstSyncMask |= vk::BarrierSyncToVulkan(gb.dstSync);
        srcAccessMask |= vk::BarrierAccessToVulkan(gb.srcAccess);
        dstAccessMask |= vk::BarrierAccessToVulkan(gb.dstAccess);
    }
    const bool useMemoryBarrier = srcSyncMask || dstSyncMask || srcAccessMask || dstAccessMask;
    ::vk::MemoryBarrier2 memoryBarrier{
        .srcStageMask = srcSyncMask,
        .srcAccessMask = srcAccessMask,
        .dstStageMask = dstSyncMask,
        .dstAccessMask = dstAccessMask,
    };

    ::vk::DependencyInfo info{
        .memoryBarrierCount = useMemoryBarrier ? 1u : 0u,
        .pMemoryBarriers = useMemoryBarrier ? &memoryBarrier : nullptr,
        .imageMemoryBarrierCount = static_cast<u32>(self.scratchImageBarriers.size()),
        .pImageMemoryBarriers = self.scratchImageBarriers.data(),
    };
    self.commandBuffer->pipelineBarrier2(info);
}

void RHICommandList::BeginRendering(const RHIDrawResources& resources)
{
    auto& self = Impl();
    VEX_ASSERT(!self.isRendering,
               "Cannot call BeginRendering when already rendering, you must have forgotten to call EndRendering!");

    ::vk::Rect2D maxArea{ { 0, 0 }, { std::numeric_limits<u32>::max(), std::numeric_limits<u32>::max() } };
    for (const RHIRenderTargetView& renderTarget : resources.renderTargets)
    {
        const auto [w, h, d] =
            TextureUtil::GetMipSize(renderTarget.texture->GetDesc(), renderTarget.view.subresource.startMip);
        maxArea.extent.width = std::min(w, maxArea.extent.width);
        maxArea.extent.height = std::min(h, maxArea.extent.height);
    }
    if (resources.depthStencil)
    {
        const auto [w, h, d] = TextureUtil::GetMipSize(resources.depthStencil->texture->GetDesc(),
                                                       resources.depthStencil->view.subresource.startMip);
        maxArea.extent.width = std::min(w, maxArea.extent.width);
        maxArea.extent.height = std::min(h, maxArea.extent.height);
    }

    InlineVector<::vk::RenderingAttachmentInfo, GMaxSimultaneousRenderTargetCount> colorAttachmentsInfo(
        resources.renderTargets.size());

    std::ranges::transform(resources.renderTargets,
                           colorAttachmentsInfo.begin(),
                           [](const RHIRenderTargetView& rtViews)
                           {
                               return ::vk::RenderingAttachmentInfo{
                                   .imageView = rtViews.rhiView->Impl().GetNativeImageView(),
                                   .imageLayout = ::vk::ImageLayout::eGeneral,
                               };
                           });

    std::optional<::vk::RenderingAttachmentInfo> depthInfo;
    if (resources.depthStencil && resources.depthStencil->texture->GetDesc().usage.IsSet(TextureUsage::DepthStencil))
    {
        depthInfo = ::vk::RenderingAttachmentInfo{
            .imageView = resources.depthStencil->rhiView->Impl().GetNativeImageView(),
            .imageLayout = ::vk::ImageLayout::eGeneral,
        };
    }

    u32 layerCount = 1;
    if (!resources.renderTargets.empty())
    {
        layerCount = resources.renderTargets[0].view.subresource.sliceCount;
    }
    else if (resources.depthStencil)
    {
        layerCount = resources.depthStencil->view.subresource.sliceCount;
    }

    const ::vk::RenderingInfo info{
        .renderArea = maxArea,
        .layerCount = layerCount,
        .viewMask = 0,
        .colorAttachmentCount = static_cast<u32>(colorAttachmentsInfo.size()),
        .pColorAttachments = colorAttachmentsInfo.data(),
        .pDepthAttachment = depthInfo ? &*depthInfo : nullptr,
        .pStencilAttachment =
            depthInfo && FormatUtil::IsDepthAndStencilFormat(resources.depthStencil->texture->GetDesc().format)
                ? &*depthInfo
                : nullptr,
    };

    self.commandBuffer->beginRendering(info);
    self.isRendering = true;
}

void RHICommandList::EndRendering()
{
    auto& self = Impl();
    VEX_ASSERT(self.isRendering, "Cannot call EndRendering without calling BeginRendering first.");
    self.isRendering = false;
    self.commandBuffer->endRendering();
}

void RHICommandList::Draw(u32 vertexCount, u32 instanceCount, u32 vertexOffset, u32 instanceOffset)
{
    auto& self = Impl();
    if (!self.cachedViewport || !self.cachedScissor)
    {
        VEX_LOG(Fatal, "SetScissor and SetViewport need to be called before Draw is ever called");
    }

    if (!self.isRendering)
    {
        VEX_LOG(Fatal, "You need to call BeginRendering before calling any draw commands");
    }

    self.commandBuffer->setViewportWithCount(1, &*self.cachedViewport);
    self.commandBuffer->setScissorWithCount(1, &*self.cachedScissor);
    self.commandBuffer->draw(vertexCount, instanceCount, vertexOffset, instanceOffset);
}

void RHICommandList::DrawIndexed(
    u32 indexCount, u32 instanceCount, u32 indexOffset, i32 vertexOffset, u32 instanceOffset)
{
    auto& self = Impl();
    if (!self.cachedViewport || !self.cachedScissor)
    {
        VEX_LOG(Fatal, "SetScissor and SetViewport need to be called before Draw is ever called");
    }

    if (!self.isRendering)
    {
        VEX_LOG(Fatal, "You need to call BeginRendering before calling any draw commands");
    }

    self.commandBuffer->setViewportWithCount(1, &*self.cachedViewport);
    self.commandBuffer->setScissorWithCount(1, &*self.cachedScissor);
    self.commandBuffer->drawIndexed(indexCount, instanceCount, indexOffset, vertexOffset, instanceOffset);
}

void RHICommandList::SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers)
{
    auto& self = Impl();
    std::vector<::vk::Buffer> vkBuffers;
    vkBuffers.reserve(vertexBuffers.size());
    std::vector<::vk::DeviceSize> vkOffsets;
    vkOffsets.reserve(vkBuffers.size());
    for (auto& [buffer, view] : vertexBuffers)
    {
        vkBuffers.emplace_back(buffer->Impl().GetNativeBuffer());
        vkOffsets.push_back(view.region.byteOffset);
    }

    self.commandBuffer->bindVertexBuffers(startSlot,
                                          static_cast<u32>(vkBuffers.size()),
                                          vkBuffers.data(),
                                          vkOffsets.data());
}

void RHICommandList::SetIndexBuffer(const RHIIndexBufferView& indexBuffer)
{
    auto& self = Impl();
    ::vk::IndexType indexType;
    switch (indexBuffer.view.format)
    {
    case IndexFormat::U16:
        indexType = ::vk::IndexType::eUint16;
        break;
    case IndexFormat::U32:
        indexType = ::vk::IndexType::eUint32;
        break;
    default:
        VEX_LOG(Fatal,
                "Unsupported index buffer format: {}. Vex only supports u16 and u32 index formats.",
                indexBuffer.view.format);
        std::unreachable();
    }

    self.commandBuffer->bindIndexBuffer(indexBuffer.buffer->Impl().GetNativeBuffer(),
                                        indexBuffer.view.region.byteOffset,
                                        indexType);
}

void RHICommandList::Dispatch(const std::array<u32, 3>& groupCount)
{
    auto& self = Impl();
    self.commandBuffer->dispatch(groupCount[0], groupCount[1], groupCount[2]);
}

void RHICommandList::DispatchMesh(const std::array<u32, 3>& groupCount)
{
    auto& self = Impl();
    if (!self.cachedViewport || !self.cachedScissor)
    {
        VEX_LOG(Fatal, "SetScissor and SetViewport need to be called before Draw is ever called");
    }

    if (!self.isRendering)
    {
        VEX_LOG(Fatal, "You need to call BeginRendering before calling any draw commands");
    }

    self.commandBuffer->setViewportWithCount(1, &*self.cachedViewport);
    self.commandBuffer->setScissorWithCount(1, &*self.cachedScissor);
    self.commandBuffer->drawMeshTasksEXT(groupCount[0], groupCount[1], groupCount[2]);
}

void RHICommandList::TraceRays(const TraceRaysDesc& rayTracingArgs,
                               const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    auto& self = Impl();
    ::vk::StridedDeviceAddressRegionKHR rayGenAddress{}, rayMissAddress{}, hitGroupAddress{}, callableAddress{};

    if (rayTracingPipelineState.Impl().rayGenTable)
        rayGenAddress = rayTracingPipelineState.Impl().rayGenTable->GetDeviceRegion(rayTracingArgs.rayGenShaderIndex);

    if (rayTracingPipelineState.Impl().rayMissTable)
        rayMissAddress =
            rayTracingPipelineState.Impl().rayMissTable->GetDeviceRegion(rayTracingArgs.rayMissShaderIndex);

    if (rayTracingPipelineState.Impl().groupHitTable)
        hitGroupAddress =
            rayTracingPipelineState.Impl().groupHitTable->GetDeviceRegion(rayTracingArgs.hitGroupShaderIndex);

    if (rayTracingPipelineState.Impl().rayCallableTable)
        callableAddress =
            rayTracingPipelineState.Impl().rayCallableTable->GetDeviceRegion(rayTracingArgs.rayCallableShaderIndex);

    self.commandBuffer->traceRaysKHR(rayGenAddress,
                                     rayMissAddress,
                                     hitGroupAddress,
                                     callableAddress,
                                     rayTracingArgs.width,
                                     rayTracingArgs.height,
                                     rayTracingArgs.depth);
}

void RHICommandList::GenerateMips(RHITexture& texture, const TextureSubresource& subresource)
{
    auto& self = Impl();
    bool isDepthStencilFormat = FormatUtil::IsDepthOrDepthStencilFormat(texture.GetDesc().format);
    ::vk::ImageAspectFlags aspectMask =
        isDepthStencilFormat ? ::vk::ImageAspectFlagBits::eDepth : ::vk::ImageAspectFlagBits::eColor;

    u16 sourceMip = subresource.startMip;

    i32 mipWidth = std::max<i32>(1, texture.GetDesc().width >> sourceMip);
    i32 mipHeight = std::max<i32>(1, texture.GetDesc().height >> sourceMip);
    i32 mipDepth = std::max<i32>(1, texture.GetDesc().GetDepth() >> sourceMip);

    for (u16 i = sourceMip + 1; i < subresource.startMip + subresource.GetMipCount(texture.GetDesc()); ++i)
    {
        // Wait for the previous mip to be done writing to.
        EmitBarriers({},
                     {},
                     { GlobalBarrier{ .srcSync = BarrierSync::AllCommands,
                                      .dstSync = BarrierSync::Blit,
                                      .srcAccess = BarrierAccess::MemoryWrite,
                                      .dstAccess = BarrierAccess::CopySource } });

        ::vk::ImageBlit blit{};
        blit.srcSubresource.aspectMask = aspectMask;
        blit.srcSubresource.mipLevel = i - 1;
        blit.srcSubresource.baseArrayLayer = subresource.startSlice;
        blit.srcSubresource.layerCount = subresource.GetSliceCount(texture.GetDesc());
        blit.srcOffsets[0] = ::vk::Offset3D{ 0, 0, 0 };
        blit.srcOffsets[1] = ::vk::Offset3D{ mipWidth, mipHeight, mipDepth };

        blit.dstSubresource.aspectMask = aspectMask;
        blit.dstSubresource.mipLevel = i;
        blit.dstSubresource.baseArrayLayer = subresource.startSlice;
        blit.dstSubresource.layerCount = subresource.GetSliceCount(texture.GetDesc());
        blit.dstOffsets[0] = ::vk::Offset3D{ 0, 0, 0 };
        blit.dstOffsets[1] = ::vk::Offset3D{ mipWidth > 1 ? mipWidth / 2 : 1,
                                             mipHeight > 1 ? mipHeight / 2 : 1,
                                             mipDepth > 1 ? mipDepth / 2 : 1 };

        self.commandBuffer->blitImage(texture.Impl().GetNativeTexture(),
                                      ::vk::ImageLayout::eGeneral,
                                      texture.Impl().GetNativeTexture(),
                                      ::vk::ImageLayout::eGeneral,
                                      blit,
                                      ::vk::Filter::eLinear);

        mipWidth = std::max(1u, mipWidth / 2u);
        mipHeight = std::max(1u, mipHeight / 2u);
        mipDepth = std::max(1u, mipDepth / 2u);
    }

    EmitBarriers({},
                 {},
                 { GlobalBarrier{
                     .srcSync = BarrierSync::Blit,
                     .dstSync = BarrierSync::AllCommands,
                     .srcAccess = BarrierAccess::MemoryWrite,
                     .dstAccess = BarrierAccess::MemoryRead,
                 } });
}

QueryHandle RHICommandList::BeginTimestampQuery()
{
    auto& self = Impl();
    VEX_ASSERT(queryPool);

    QueryHandle handle = queryPool->AllocateQuery(GetQueue());

    self.commandBuffer->resetQueryPool(queryPool->Impl().GetNativeQueryPool(), handle.GetIndex() * 2, 2);
    self.commandBuffer->writeTimestamp(::vk::PipelineStageFlagBits::eTopOfPipe,
                                       queryPool->Impl().GetNativeQueryPool(),
                                       handle.GetIndex() * 2);
    queries.push_back(handle);
    return handle;
}

void RHICommandList::EndTimestampQuery(QueryHandle handle)
{
    auto& self = Impl();
    VEX_ASSERT(queryPool);
    self.commandBuffer->writeTimestamp(::vk::PipelineStageFlagBits::eBottomOfPipe,
                                       queryPool->Impl().GetNativeQueryPool(),
                                       (handle.GetIndex() * 2) + 1);
}

void RHICommandList::ResolveTimestampQueries(u32 firstQuery, u32 queryCount)
{
    auto& self = Impl();
    VEX_ASSERT(queryPool);
    self.commandBuffer->copyQueryPoolResults(queryPool->Impl().GetNativeQueryPool(),
                                             firstQuery,
                                             queryCount,
                                             queryPool->GetTimestampBuffer().Impl().GetNativeBuffer(),
                                             firstQuery * sizeof(u64),
                                             sizeof(u64),
                                             ::vk::QueryResultFlagBits::e64 | ::vk::QueryResultFlagBits::eWait);
}

void RHICommandList::BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer)
{
    auto& self = Impl();
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = ::vk::AccelerationStructureTypeKHR::eBottomLevel,
        .flags = vk::ASBuildFlagsToVkASBuildFlags(as.GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(as.Impl().geometries.size()),
        .pGeometries = as.Impl().geometries.data(),
    };

    asBuildInfo.dstAccelerationStructure = *as.Impl().vkAccelerationStructure;
    asBuildInfo.scratchData.deviceAddress = scratchBuffer.Impl().GetDeviceAddress();

    self.commandBuffer->buildAccelerationStructuresKHR({ asBuildInfo }, { as.Impl().ranges.data() });
}

void RHICommandList::BuildTLAS(RHIAccelerationStructure& as,
                               RHIBuffer& scratchBuffer,
                               RHIBuffer& uploadBuffer,
                               const RHITLASBuildDesc& desc)
{
    auto& self = Impl();
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = ::vk::AccelerationStructureTypeKHR::eTopLevel,
        .flags = vk::ASBuildFlagsToVkASBuildFlags(as.GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(as.Impl().geometries.size()),
        .pGeometries = as.Impl().geometries.data(),
    };

    asBuildInfo.dstAccelerationStructure = *as.Impl().vkAccelerationStructure;
    asBuildInfo.scratchData.deviceAddress = scratchBuffer.Impl().GetDeviceAddress();

    self.commandBuffer->buildAccelerationStructuresKHR({ asBuildInfo }, { as.Impl().ranges.data() });
}

void RHICommandList::Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescriptions)
{
    auto& self = Impl();
    const auto& srcDesc = src.GetDesc();
    const auto& dstDesc = dst.GetDesc();

    std::vector<::vk::ImageCopy> copyRegions{};

    const ::vk::ImageAspectFlags srcAspectMask = vk::VkTextureUtil::GetFormatAspectFlags(srcDesc.format);
    const ::vk::ImageAspectFlags dstAspectMask = vk::VkTextureUtil::GetFormatAspectFlags(dstDesc.format);

    copyRegions.reserve(textureCopyDescriptions.size());
    for (const auto& [srcRegion, dstRegion] : textureCopyDescriptions)
    {
        for (u16 i = 0; i < srcRegion.subresource.GetMipCount(srcDesc); ++i)
        {
            const u16 srcMip = srcRegion.subresource.startMip + i;
            const u16 dstMip = dstRegion.subresource.startMip + i;
            copyRegions.push_back(::vk::ImageCopy{
                .srcSubresource = { .aspectMask = srcAspectMask,
                                    .mipLevel = srcMip,
                                    .baseArrayLayer = srcRegion.subresource.startSlice,
                                    .layerCount = srcRegion.subresource.GetSliceCount(srcDesc) },
                .srcOffset = ::vk::Offset3D(srcRegion.offset.x, srcRegion.offset.y, srcRegion.offset.z),
                .dstSubresource = { .aspectMask = dstAspectMask,
                                    .mipLevel = dstMip,
                                    .baseArrayLayer = dstRegion.subresource.startSlice,
                                    .layerCount = dstRegion.subresource.GetSliceCount(dstDesc) },
                .dstOffset = ::vk::Offset3D(dstRegion.offset.x, dstRegion.offset.y, dstRegion.offset.z),
                .extent = ::vk::Extent3D{ dstRegion.extent.GetWidth(dstDesc, dstMip),
                                          dstRegion.extent.GetHeight(dstDesc, dstMip),
                                          dstRegion.extent.GetDepth(dstDesc, dstMip) },
            });
        }
    }

    self.commandBuffer->copyImage(src.Impl().GetNativeTexture(),
                                  ::vk::ImageLayout::eGeneral,
                                  dst.Impl().GetNativeTexture(),
                                  ::vk::ImageLayout::eGeneral,
                                  static_cast<u32>(copyRegions.size()),
                                  copyRegions.data());
}

void RHICommandList::Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription)
{
    auto& self = Impl();
    const ::vk::BufferCopy copy{ .srcOffset = bufferCopyDescription.srcOffset,
                                 .dstOffset = bufferCopyDescription.dstOffset,
                                 .size = bufferCopyDescription.byteSize };
    self.commandBuffer->copyBuffer(src.Impl().GetNativeBuffer(), dst.Impl().GetNativeBuffer(), 1, &copy);
}

void RHICommandList::Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto& self = Impl();
    auto regions = vk::CommandList_Internal::GetBufferImageCopyFromBufferToImageDescriptions(dst, copyDescriptions);
    self.commandBuffer->copyBufferToImage(src.Impl().GetNativeBuffer(),
                                          dst.Impl().GetNativeTexture(),
                                          ::vk::ImageLayout::eGeneral,
                                          static_cast<u32>(regions.size()),
                                          regions.data());
}

void RHICommandList::Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto& self = Impl();
    auto regions = vk::CommandList_Internal::GetBufferImageCopyFromBufferToImageDescriptions(src, copyDescriptions);
    self.commandBuffer->copyImageToBuffer(src.Impl().GetNativeTexture(),
                                          ::vk::ImageLayout::eGeneral,
                                          dst.Impl().GetNativeBuffer(),
                                          static_cast<u32>(regions.size()),
                                          regions.data());
}

void RHICommandList::Copy(RHITexture& src, RHITexture& dst)
{
    Copy(src, dst, { TextureCopyDesc{} });
}

void RHICommandList::EmitBeginEvent(const char* label, std::array<float, 3> color)
{
    Impl().commandBuffer->beginDebugUtilsLabelEXT(::vk::DebugUtilsLabelEXT{
        .pLabelName = label,
        .color = std::array<float, 4>{ color[0], color[1], color[2], 1 },
    });
}

void RHICommandList::EmitEndEvent()
{
    Impl().commandBuffer->endDebugUtilsLabelEXT();
}

} // namespace vex
