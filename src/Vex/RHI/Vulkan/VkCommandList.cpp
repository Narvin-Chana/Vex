#include "VkCommandList.h"

#include <algorithm>
#include <ranges>

#include <Vex/Core/Utility/Algorithms.h>
#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/DrawHelpers.h>
#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIPhysicalDevice.h>
#include <Vex/RHI/RayTracing.h>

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
    auto& ctx = Impl().ctx;
    auto& commandBuffer = Impl().commandBuffer;
    emitGPUScopedEvents =
        ctx->settings->runtime.emitGPUScopedEvents && VULKAN_HPP_DEFAULT_DISPATCHER.vkCmdBeginDebugUtilsLabelEXT;
    VEX_VK_CHECK << commandBuffer->reset();

    constexpr ::vk::CommandBufferBeginInfo beginInfo{};
    VEX_VK_CHECK << commandBuffer->begin(beginInfo);
    InvalidatePipelineState();
}

void RHICommandList::EndRecording()
{
    auto& commandBuffer = Impl().commandBuffer;
    VEX_VK_CHECK << commandBuffer->end();
}

void RHICommandList::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
{
    auto& cachedViewport = Impl().cachedViewport;
    // Manipulation to match behavior of DX12 and other APIs (this allows for hlsl shader code to work the same across
    // different apis).
    // This consists of moving the (x=0, y=0) point from the bottom-left (vk convention) to the top-left (dx, metal and
    // console convention).
    cachedViewport = {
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
    auto& cachedScissor = Impl().cachedScissor;
    cachedScissor = {
        .offset = { .x = x, .y = y },
        .extent = { .width = width, .height = height },
    };
}

void RHICommandList::SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& boundGraphicsPipeline = Impl().boundGraphicsPipeline;
    const ::vk::Pipeline pipeline = *graphicsPipelineState.Impl().graphicsPipeline;
    if (pipeline == boundGraphicsPipeline)
    {
        return;
    }
    commandBuffer->bindPipeline(::vk::PipelineBindPoint::eGraphics, pipeline);
    boundGraphicsPipeline = pipeline;
}

void RHICommandList::SetPipelineState(const RHIComputePipelineState& computePipelineState)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& boundComputePipeline = Impl().boundComputePipeline;
    const ::vk::Pipeline pipeline = *computePipelineState.Impl().computePipeline;
    if (pipeline == boundComputePipeline)
    {
        return;
    }
    commandBuffer->bindPipeline(::vk::PipelineBindPoint::eCompute, pipeline);
    boundComputePipeline = pipeline;
}

void RHICommandList::SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& boundRayTracingPipeline = Impl().boundRayTracingPipeline;
    const ::vk::Pipeline pipeline = *rayTracingPipelineState.Impl().rtPipeline;
    if (pipeline == boundRayTracingPipeline)
    {
        return;
    }
    commandBuffer->bindPipeline(::vk::PipelineBindPoint::eRayTracingKHR, pipeline);
    boundRayTracingPipeline = pipeline;
}

void RHICommandList::InvalidatePipelineState()
{
    auto& boundGraphicsPipeline = Impl().boundGraphicsPipeline;
    auto& boundComputePipeline = Impl().boundComputePipeline;
    auto& boundRayTracingPipeline = Impl().boundRayTracingPipeline;
    boundGraphicsPipeline = nullptr;
    boundComputePipeline = nullptr;
    boundRayTracingPipeline = nullptr;
}

void RHICommandList::SetLayout([[maybe_unused]] CommandListBindPoint bindPoint, RHIResourceLayout& layout)
{
    auto& currentPipelineLayout = Impl().currentPipelineLayout;
    currentPipelineLayout = layout.Impl().GetPipelineLayout();
}

void RHICommandList::SetConstants([[maybe_unused]] CommandListBindPoint bindPoint, Span<const byte> constants)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& currentPipelineLayout = Impl().currentPipelineLayout;
    VEX_CHECK(currentPipelineLayout.has_value(), "Must call SetLayout before set constants.");
    if (constants.empty())
    {
        return;
    }
    commandBuffer->pushConstants(*currentPipelineLayout,
                                 vk::VkResourceLayout::GetPushConstantStageFlags(),
                                 0,
                                 constants.size(),
                                 constants.data());
}

void RHICommandList::SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& resourceLayout)
{
    auto& commandBuffer = Impl().commandBuffer;
    const std::array descriptorSets{ *descriptorPool.Impl().GetBindlessSet().descriptorSet,
                                     resourceLayout.Impl().GetStaticSamplerDescriptorSet() };
    switch (type)
    {
    case QueueTypes::Graphics:
        commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eGraphics,
                                          resourceLayout.Impl().GetPipelineLayout(),
                                          0,
                                          descriptorSets.size(),
                                          descriptorSets.data(),
                                          0,
                                          nullptr);
    case QueueTypes::Compute:
        commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eCompute,
                                          resourceLayout.Impl().GetPipelineLayout(),
                                          0,
                                          descriptorSets.size(),
                                          descriptorSets.data(),
                                          0,
                                          nullptr);
        commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eRayTracingKHR,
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
    auto& commandBuffer = Impl().commandBuffer;
    commandBuffer->setPrimitiveRestartEnable(inputAssembly.primitiveRestartEnabled);
    commandBuffer->setPrimitiveTopology(vk::GraphicsPiplineUtils::InputTopologyToVkTopology(inputAssembly.topology));
}

void RHICommandList::SetBlendConstants(std::array<float, 4> colorBlendConstants)
{
    auto& commandBuffer = Impl().commandBuffer;
    commandBuffer->setBlendConstants(colorBlendConstants.data());
}

void RHICommandList::SetStencilReference(u8 frontStencilReference, u8 backStencilReference)
{
    auto& commandBuffer = Impl().commandBuffer;
    if (frontStencilReference == backStencilReference)
    {
        commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eFrontAndBack, frontStencilReference);
        return;
    }

    commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eFront, frontStencilReference);
    commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eBack, backStencilReference);
}

void RHICommandList::SetDepthBounds(float minDepthBounds, float maxDepthBounds)
{
    auto& commandBuffer = Impl().commandBuffer;
    commandBuffer->setDepthBounds(minDepthBounds, maxDepthBounds);
}

RHITextureState RHICommandList::GetClearTextureBarrierState(const TextureDesc& desc,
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
                                  const TextureClearValue& clearValue,
                                  Span<const TextureClearRect> clearRects)
{
    auto& commandBuffer = Impl().commandBuffer;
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
            commandBuffer->clearDepthStencilImage(texture.Impl().GetNativeTexture(),
                                                  ::vk::ImageLayout::eGeneral,
                                                  &clearVal,
                                                  1,
                                                  &ranges);
        }
        else
        {
            ::vk::ClearColorValue clearVal{ .float32 = clearValue.color };
            commandBuffer->clearColorImage(texture.Impl().GetNativeTexture(),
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
            });
            clearAttachment.clearValue.color = ::vk::ClearColorValue{ .float32 = clearValue.color };
        }

        BeginRendering(resources);
        commandBuffer->clearAttachments(1, &clearAttachment, rects.size(), rects.data());
        EndRendering();
    }
}

void RHICommandList::EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                                  Span<const RHITextureBarrier> textureBarriers,
                                  Span<const GlobalBarrier> globalBarriers)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& scratchImageBarriers = Impl().scratchImageBarriers;
    ::vk::PipelineStageFlags2 srcSyncMask;
    ::vk::PipelineStageFlags2 dstSyncMask;
    ::vk::AccessFlags2 srcAccessMask;
    ::vk::AccessFlags2 dstAccessMask;

    scratchImageBarriers.clear();
    scratchImageBarriers.reserve(textureBarriers.size());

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
            scratchImageBarriers.push_back(std::move(ib));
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
        .imageMemoryBarrierCount = static_cast<u32>(scratchImageBarriers.size()),
        .pImageMemoryBarriers = scratchImageBarriers.data(),
    };
    commandBuffer->pipelineBarrier2(info);
}

void RHICommandList::BeginRendering(const RHIDrawResources& resources)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& isRendering = Impl().isRendering;
    VEX_ASSERT(!isRendering,
               "Cannot call BeginRendering when already rendering, you must have forgotten to call EndRendering!");

    ::vk::Rect2D maxArea{ { 0, 0 }, { std::numeric_limits<u32>::max(), std::numeric_limits<u32>::max() } };
    for (const auto& [texture, view] : resources.renderTargets)
    {
        const auto [w, h, d] = TextureUtil::GetMipSize(texture->GetDesc(), view.subresource.startMip);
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
                                   .imageView = rtViews.texture->Impl().GetOrCreateImageView(rtViews.view),
                                   .imageLayout = ::vk::ImageLayout::eGeneral,
                               };
                           });

    std::optional<::vk::RenderingAttachmentInfo> depthInfo;
    if (resources.depthStencil && resources.depthStencil->texture->GetDesc().usage.IsSet(TextureUsage::DepthStencil))
    {
        depthInfo = ::vk::RenderingAttachmentInfo{
            .imageView = resources.depthStencil->texture->Impl().GetOrCreateImageView(resources.depthStencil->view),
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

    commandBuffer->beginRendering(info);
    isRendering = true;
}

void RHICommandList::EndRendering()
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& isRendering = Impl().isRendering;
    VEX_ASSERT(isRendering, "Cannot call EndRendering without calling BeginRendering first.");
    isRendering = false;
    commandBuffer->endRendering();
}

void RHICommandList::Draw(u32 vertexCount, u32 instanceCount, u32 vertexOffset, u32 instanceOffset)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& isRendering = Impl().isRendering;
    auto& cachedViewport = Impl().cachedViewport;
    auto& cachedScissor = Impl().cachedScissor;
    if (!cachedViewport || !cachedScissor)
    {
        VEX_LOG(Fatal, "SetScissor and SetViewport need to be called before Draw is ever called");
    }

    if (!isRendering)
    {
        VEX_LOG(Fatal, "You need to call BeginRendering before calling any draw commands");
    }

    commandBuffer->setViewportWithCount(1, &*cachedViewport);
    commandBuffer->setScissorWithCount(1, &*cachedScissor);
    commandBuffer->draw(vertexCount, instanceCount, vertexOffset, instanceOffset);
}

void RHICommandList::DrawIndexed(
    u32 indexCount, u32 instanceCount, u32 indexOffset, i32 vertexOffset, u32 instanceOffset)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& isRendering = Impl().isRendering;
    auto& cachedViewport = Impl().cachedViewport;
    auto& cachedScissor = Impl().cachedScissor;
    if (!cachedViewport || !cachedScissor)
    {
        VEX_LOG(Fatal, "SetScissor and SetViewport need to be called before Draw is ever called");
    }

    if (!isRendering)
    {
        VEX_LOG(Fatal, "You need to call BeginRendering before calling any draw commands");
    }

    commandBuffer->setViewportWithCount(1, &*cachedViewport);
    commandBuffer->setScissorWithCount(1, &*cachedScissor);
    commandBuffer->drawIndexed(indexCount, instanceCount, indexOffset, vertexOffset, instanceOffset);
}

void RHICommandList::SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers)
{
    auto& commandBuffer = Impl().commandBuffer;
    std::vector<::vk::Buffer> vkBuffers;
    vkBuffers.reserve(vertexBuffers.size());
    std::vector<::vk::DeviceSize> vkOffsets;
    vkOffsets.reserve(vkBuffers.size());
    for (auto& [buffer, view] : vertexBuffers)
    {
        vkBuffers.emplace_back(buffer->Impl().GetNativeBuffer());
        vkOffsets.push_back(view.region.byteOffset);
    }

    commandBuffer->bindVertexBuffers(startSlot, static_cast<u32>(vkBuffers.size()), vkBuffers.data(), vkOffsets.data());
}

void RHICommandList::SetIndexBuffer(const RHIIndexBufferView& indexBuffer)
{
    auto& commandBuffer = Impl().commandBuffer;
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

    commandBuffer->bindIndexBuffer(indexBuffer.buffer->Impl().GetNativeBuffer(),
                                   indexBuffer.view.region.byteOffset,
                                   indexType);
}

void RHICommandList::Dispatch(const std::array<u32, 3>& groupCount)
{
    auto& commandBuffer = Impl().commandBuffer;
    commandBuffer->dispatch(groupCount[0], groupCount[1], groupCount[2]);
}

void RHICommandList::DispatchMesh(const std::array<u32, 3>& groupCount)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto& isRendering = Impl().isRendering;
    auto& cachedViewport = Impl().cachedViewport;
    auto& cachedScissor = Impl().cachedScissor;
    if (!cachedViewport || !cachedScissor)
    {
        VEX_LOG(Fatal, "SetScissor and SetViewport need to be called before Draw is ever called");
    }

    if (!isRendering)
    {
        VEX_LOG(Fatal, "You need to call BeginRendering before calling any draw commands");
    }

    commandBuffer->setViewportWithCount(1, &*cachedViewport);
    commandBuffer->setScissorWithCount(1, &*cachedScissor);
    commandBuffer->drawMeshTasksEXT(groupCount[0], groupCount[1], groupCount[2]);
}

void RHICommandList::TraceRays(const TraceRaysDesc& rayTracingArgs,
                               const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    auto& commandBuffer = Impl().commandBuffer;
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

    commandBuffer->traceRaysKHR(rayGenAddress,
                                rayMissAddress,
                                hitGroupAddress,
                                callableAddress,
                                rayTracingArgs.width,
                                rayTracingArgs.height,
                                rayTracingArgs.depth);
}

void RHICommandList::GenerateMips(RHITexture& texture, const TextureSubresource& subresource)
{
    auto& commandBuffer = Impl().commandBuffer;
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

        commandBuffer->blitImage(texture.Impl().GetNativeTexture(),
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
    auto& commandBuffer = Impl().commandBuffer;
    VEX_ASSERT(queryPool);

    QueryHandle handle = queryPool->AllocateQuery(GetQueue());

    commandBuffer->resetQueryPool(queryPool->Impl().GetNativeQueryPool(), handle.GetIndex() * 2, 2);
    commandBuffer->writeTimestamp(::vk::PipelineStageFlagBits::eTopOfPipe,
                                  queryPool->Impl().GetNativeQueryPool(),
                                  handle.GetIndex() * 2);
    queries.push_back(handle);
    return handle;
}

void RHICommandList::EndTimestampQuery(QueryHandle handle)
{
    auto& commandBuffer = Impl().commandBuffer;
    VEX_ASSERT(queryPool);
    commandBuffer->writeTimestamp(::vk::PipelineStageFlagBits::eBottomOfPipe,
                                  queryPool->Impl().GetNativeQueryPool(),
                                  (handle.GetIndex() * 2) + 1);
}

void RHICommandList::ResolveTimestampQueries(u32 firstQuery, u32 queryCount)
{
    auto& commandBuffer = Impl().commandBuffer;
    VEX_ASSERT(queryPool);
    commandBuffer->copyQueryPoolResults(queryPool->Impl().GetNativeQueryPool(),
                                        firstQuery,
                                        queryCount,
                                        queryPool->GetTimestampBuffer().Impl().GetNativeBuffer(),
                                        firstQuery * sizeof(u64),
                                        sizeof(u64),
                                        ::vk::QueryResultFlagBits::e64 | ::vk::QueryResultFlagBits::eWait);
}

void RHICommandList::BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer)
{
    auto& commandBuffer = Impl().commandBuffer;
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = ::vk::AccelerationStructureTypeKHR::eBottomLevel,
        .flags = vk::ASBuildFlagsToVkASBuildFlags(as.GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(as.Impl().geometries.size()),
        .pGeometries = as.Impl().geometries.data(),
    };

    asBuildInfo.dstAccelerationStructure = *as.Impl().vkAccelerationStructure;
    asBuildInfo.scratchData.deviceAddress = scratchBuffer.Impl().GetDeviceAddress();

    commandBuffer->buildAccelerationStructuresKHR({ asBuildInfo }, { as.Impl().ranges.data() });
}

void RHICommandList::BuildTLAS(RHIAccelerationStructure& as,
                               RHIBuffer& scratchBuffer,
                               RHIBuffer& uploadBuffer,
                               const RHITLASBuildDesc& desc)
{
    auto& commandBuffer = Impl().commandBuffer;
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = ::vk::AccelerationStructureTypeKHR::eTopLevel,
        .flags = vk::ASBuildFlagsToVkASBuildFlags(as.GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(as.Impl().geometries.size()),
        .pGeometries = as.Impl().geometries.data(),
    };

    asBuildInfo.dstAccelerationStructure = *as.Impl().vkAccelerationStructure;
    asBuildInfo.scratchData.deviceAddress = scratchBuffer.Impl().GetDeviceAddress();

    commandBuffer->buildAccelerationStructuresKHR({ asBuildInfo }, { as.Impl().ranges.data() });
}

void RHICommandList::Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescriptions)
{
    auto& commandBuffer = Impl().commandBuffer;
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

    commandBuffer->copyImage(src.Impl().GetNativeTexture(),
                             ::vk::ImageLayout::eGeneral,
                             dst.Impl().GetNativeTexture(),
                             ::vk::ImageLayout::eGeneral,
                             static_cast<u32>(copyRegions.size()),
                             copyRegions.data());
}

void RHICommandList::Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription)
{
    auto& commandBuffer = Impl().commandBuffer;
    const ::vk::BufferCopy copy{ .srcOffset = bufferCopyDescription.srcOffset,
                                 .dstOffset = bufferCopyDescription.dstOffset,
                                 .size = bufferCopyDescription.byteSize };
    commandBuffer->copyBuffer(src.Impl().GetNativeBuffer(), dst.Impl().GetNativeBuffer(), 1, &copy);
}

void RHICommandList::Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto regions = vk::CommandList_Internal::GetBufferImageCopyFromBufferToImageDescriptions(dst, copyDescriptions);
    commandBuffer->copyBufferToImage(src.Impl().GetNativeBuffer(),
                                     dst.Impl().GetNativeTexture(),
                                     ::vk::ImageLayout::eGeneral,
                                     static_cast<u32>(regions.size()),
                                     regions.data());
}

void RHICommandList::Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto& commandBuffer = Impl().commandBuffer;
    auto regions = vk::CommandList_Internal::GetBufferImageCopyFromBufferToImageDescriptions(src, copyDescriptions);
    commandBuffer->copyImageToBuffer(src.Impl().GetNativeTexture(),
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
