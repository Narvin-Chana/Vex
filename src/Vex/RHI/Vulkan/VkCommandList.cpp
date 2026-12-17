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
#include <Vex/RHI/Vulkan/VkScopedGPUEvent.h>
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

void VkCommandList::Open()
{
    emitGPUScopedEvents =
        ctx->settings->runtime.emitGPUScopedEvents && VULKAN_HPP_DEFAULT_DISPATCHER.vkCmdBeginDebugUtilsLabelEXT;
    VEX_VK_CHECK << commandBuffer->reset();

    constexpr ::vk::CommandBufferBeginInfo beginInfo{};
    VEX_VK_CHECK << commandBuffer->begin(beginInfo);
    InvalidatePipelineState();

    RHICommandListBase::Open();
}

void VkCommandList::Close()
{
    RHICommandListBase::Close();

    VEX_VK_CHECK << commandBuffer->end();
}

void VkCommandList::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
{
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

void VkCommandList::SetScissor(i32 x, i32 y, u32 width, u32 height)
{
    cachedScissor = {
        .offset = { .x = x, .y = y },
        .extent = { .width = width, .height = height },
    };
}

void VkCommandList::SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState)
{
    const ::vk::Pipeline pipeline = *graphicsPipelineState.graphicsPipeline;
    if (pipeline == boundGraphicsPipeline)
    {
        return;
    }
    commandBuffer->bindPipeline(::vk::PipelineBindPoint::eGraphics, pipeline);
    boundGraphicsPipeline = pipeline;
}

void VkCommandList::SetPipelineState(const RHIComputePipelineState& computePipelineState)
{
    const ::vk::Pipeline pipeline = *computePipelineState.computePipeline;
    if (pipeline == boundComputePipeline)
    {
        return;
    }
    commandBuffer->bindPipeline(::vk::PipelineBindPoint::eCompute, pipeline);
    boundComputePipeline = pipeline;
}

void VkCommandList::SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    const ::vk::Pipeline pipeline = *rayTracingPipelineState.rtPipeline;
    if (pipeline == boundRayTracingPipeline)
    {
        return;
    }
    commandBuffer->bindPipeline(::vk::PipelineBindPoint::eRayTracingKHR, pipeline);
    boundRayTracingPipeline = pipeline;
}

void VkCommandList::InvalidatePipelineState()
{
    boundGraphicsPipeline = nullptr;
    boundComputePipeline = nullptr;
    boundRayTracingPipeline = nullptr;
}

void VkCommandList::SetLayout([[maybe_unused]] CommandListBindPoint bindPoint, RHIResourceLayout& layout)
{
    currentPipelineLayout = layout.GetPipelineLayout();
}

void VkCommandList::SetConstants([[maybe_unused]] CommandListBindPoint bindPoint, Span<const byte> constants)
{
    VEX_CHECK(currentPipelineLayout.has_value(), "Must call SetLayout before set constants.");
    if (constants.empty())
    {
        return;
    }
    commandBuffer->pushConstants(*currentPipelineLayout,
                                 RHIResourceLayout::GetPushConstantStageFlags(),
                                 0,
                                 constants.size(),
                                 constants.data());
}

void VkCommandList::SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& resourceLayout)
{
    const std::array descriptorSets{ *descriptorPool.bindlessSet->descriptorSet,
                                     resourceLayout.GetStaticSamplerDescriptorSet() };
    switch (type)
    {
    case QueueTypes::Graphics:
        commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eGraphics,
                                          resourceLayout.GetPipelineLayout(),
                                          0,
                                          descriptorSets.size(),
                                          descriptorSets.data(),
                                          0,
                                          nullptr);
    case QueueTypes::Compute:
        commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eCompute,
                                          resourceLayout.GetPipelineLayout(),
                                          0,
                                          descriptorSets.size(),
                                          descriptorSets.data(),
                                          0,
                                          nullptr);
        commandBuffer->bindDescriptorSets(::vk::PipelineBindPoint::eRayTracingKHR,
                                          resourceLayout.GetPipelineLayout(),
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

void VkCommandList::SetInputAssembly(InputAssembly inputAssembly)
{
    commandBuffer->setPrimitiveRestartEnable(inputAssembly.primitiveRestartEnabled);
    commandBuffer->setPrimitiveTopology(GraphicsPiplineUtils::InputTopologyToVkTopology(inputAssembly.topology));
}

void VkCommandList::SetBlendConstants(std::array<float, 4> colorBlendConstants)
{
    commandBuffer->setBlendConstants(colorBlendConstants.data());
}

void VkCommandList::SetStencilReference(u8 frontStencilReference, u8 backStencilReference)
{
    if (frontStencilReference == backStencilReference)
    {
        commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eFrontAndBack, frontStencilReference);
        return;
    }

    commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eFront, frontStencilReference);
    commandBuffer->setStencilReference(::vk::StencilFaceFlagBits::eBack, backStencilReference);
}

void VkCommandList::SetDepthBounds(float minDepthBounds, float maxDepthBounds)
{
    commandBuffer->setDepthBounds(minDepthBounds, maxDepthBounds);
}

RHITextureState VkCommandList::GetClearTextureBarrierState(const TextureDesc& desc,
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

void VkCommandList::ClearTexture(RHITexture& texture,
                                 const TextureSubresource& subresource,
                                 TextureUsage usage,
                                 const TextureClearValue& clearValue,
                                 Span<const TextureClearRect> clearRects)
{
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

void VkCommandList::EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                                 Span<const RHITextureBarrier> textureBarriers,
                                 Span<const GlobalBarrier> globalBarriers)
{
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
        const ::vk::ImageLayout oldLayout = TextureLayoutToVulkan(tb.srcLayout);
        const ::vk::ImageLayout newLayout = TextureLayoutToVulkan(tb.dstLayout);
        const bool needsLayoutTransition = oldLayout != newLayout;

        if (!isFullResource || needsLayoutTransition)
        {
            ::vk::ImageMemoryBarrier2 ib;
            ib.srcStageMask = (tb.texture->Impl().IsBackBufferTexture() && oldLayout == ::vk::ImageLayout::eUndefined)
                                  ? ::vk::PipelineStageFlagBits2::eColorAttachmentOutput
                                  : BarrierSyncToVulkan(tb.barrier.srcSync);
            ib.dstStageMask = BarrierSyncToVulkan(tb.barrier.dstSync);
            ib.srcAccessMask = BarrierAccessToVulkan(tb.barrier.srcAccess);
            ib.dstAccessMask = BarrierAccessToVulkan(tb.barrier.dstAccess);
            ib.oldLayout = oldLayout;
            ib.newLayout = newLayout;
            ib.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            ib.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            ib.image = tb.texture->Impl().GetNativeTexture();
            ib.subresourceRange = {
                .aspectMask = VkTextureUtil::GetFormatAspectFlags(desc.format),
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
            srcSyncMask |= BarrierSyncToVulkan(tb.barrier.srcSync);
            dstSyncMask |= BarrierSyncToVulkan(tb.barrier.dstSync);
            srcAccessMask |= BarrierAccessToVulkan(tb.barrier.srcAccess);
            dstAccessMask |= BarrierAccessToVulkan(tb.barrier.dstAccess);
        }
    }

    // Buffers and global barriers always fold into memory barrier.
    for (const auto& bb : bufferBarriers)
    {
        srcSyncMask |= BarrierSyncToVulkan(bb.barrier.srcSync);
        dstSyncMask |= BarrierSyncToVulkan(bb.barrier.dstSync);
        srcAccessMask |= BarrierAccessToVulkan(bb.barrier.srcAccess);
        dstAccessMask |= BarrierAccessToVulkan(bb.barrier.dstAccess);
    }
    for (const auto& gb : globalBarriers)
    {
        srcSyncMask |= BarrierSyncToVulkan(gb.srcSync);
        dstSyncMask |= BarrierSyncToVulkan(gb.dstSync);
        srcAccessMask |= BarrierAccessToVulkan(gb.srcAccess);
        dstAccessMask |= BarrierAccessToVulkan(gb.dstAccess);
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

void VkCommandList::BeginRendering(const RHIDrawResources& resources)
{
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

void VkCommandList::EndRendering()
{
    VEX_ASSERT(isRendering, "Cannot call EndRendering without calling BeginRendering first.");
    isRendering = false;
    commandBuffer->endRendering();
}

void VkCommandList::Draw(u32 vertexCount, u32 instanceCount, u32 vertexOffset, u32 instanceOffset)
{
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

void VkCommandList::DrawIndexed(
    u32 indexCount, u32 instanceCount, u32 indexOffset, i32 vertexOffset, u32 instanceOffset)
{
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

void VkCommandList::SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers)
{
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

void VkCommandList::SetIndexBuffer(const RHIIndexBufferView& indexBuffer)
{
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

void VkCommandList::Dispatch(const std::array<u32, 3>& groupCount)
{
    commandBuffer->dispatch(groupCount[0], groupCount[1], groupCount[2]);
}

void VkCommandList::DispatchMesh(const std::array<u32, 3>& groupCount)
{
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

void VkCommandList::TraceRays(const TraceRaysDesc& rayTracingArgs,
                              const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    ::vk::StridedDeviceAddressRegionKHR rayGenAddress{}, rayMissAddress{}, hitGroupAddress{}, callableAddress{};

    if (rayTracingPipelineState.rayGenTable)
        rayGenAddress = rayTracingPipelineState.rayGenTable->GetDeviceRegion(rayTracingArgs.rayGenShaderIndex);

    if (rayTracingPipelineState.rayMissTable)
        rayMissAddress = rayTracingPipelineState.rayMissTable->GetDeviceRegion(rayTracingArgs.rayMissShaderIndex);

    if (rayTracingPipelineState.groupHitTable)
        hitGroupAddress = rayTracingPipelineState.groupHitTable->GetDeviceRegion(rayTracingArgs.hitGroupShaderIndex);

    if (rayTracingPipelineState.rayCallableTable)
        callableAddress =
            rayTracingPipelineState.rayCallableTable->GetDeviceRegion(rayTracingArgs.rayCallableShaderIndex);

    commandBuffer->traceRaysKHR(rayGenAddress,
                                rayMissAddress,
                                hitGroupAddress,
                                callableAddress,
                                rayTracingArgs.width,
                                rayTracingArgs.height,
                                rayTracingArgs.depth);
}

void VkCommandList::GenerateMips(RHITexture& texture, const TextureSubresource& subresource)
{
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

QueryHandle VkCommandList::BeginTimestampQuery()
{
    VEX_ASSERT(queryPool);

    QueryHandle handle = queryPool->AllocateQuery(GetQueue());

    commandBuffer->resetQueryPool(queryPool->GetNativeQueryPool(), handle.GetIndex() * 2, 2);
    commandBuffer->writeTimestamp(::vk::PipelineStageFlagBits::eTopOfPipe,
                                  queryPool->GetNativeQueryPool(),
                                  handle.GetIndex() * 2);
    queries.push_back(handle);
    return handle;
}

void VkCommandList::EndTimestampQuery(QueryHandle handle)
{
    VEX_ASSERT(queryPool);
    commandBuffer->writeTimestamp(::vk::PipelineStageFlagBits::eBottomOfPipe,
                                  queryPool->GetNativeQueryPool(),
                                  (handle.GetIndex() * 2) + 1);
}

void VkCommandList::ResolveTimestampQueries(u32 firstQuery, u32 queryCount)
{
    VEX_ASSERT(queryPool);
    commandBuffer->copyQueryPoolResults(queryPool->GetNativeQueryPool(),
                                        firstQuery,
                                        queryCount,
                                        queryPool->GetTimestampBuffer().Impl().GetNativeBuffer(),
                                        firstQuery * sizeof(u64),
                                        sizeof(u64),
                                        ::vk::QueryResultFlagBits::e64 | ::vk::QueryResultFlagBits::eWait);
}

void VkCommandList::BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer)
{
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = ::vk::AccelerationStructureTypeKHR::eBottomLevel,
        .flags = ASBuildFlagsToVkASBuildFlags(as.GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(as.Impl().geometries.size()),
        .pGeometries = as.Impl().geometries.data(),
    };

    asBuildInfo.dstAccelerationStructure = *as.Impl().vkAccelerationStructure;
    asBuildInfo.scratchData.deviceAddress = scratchBuffer.Impl().GetDeviceAddress();

    commandBuffer->buildAccelerationStructuresKHR({ asBuildInfo }, { as.Impl().ranges.data() });
}

void VkCommandList::BuildTLAS(RHIAccelerationStructure& as,
                              RHIBuffer& scratchBuffer,
                              RHIBuffer& uploadBuffer,
                              const RHITLASBuildDesc& desc)
{
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = ::vk::AccelerationStructureTypeKHR::eTopLevel,
        .flags = ASBuildFlagsToVkASBuildFlags(as.GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(as.Impl().geometries.size()),
        .pGeometries = as.Impl().geometries.data(),
    };

    asBuildInfo.dstAccelerationStructure = *as.Impl().vkAccelerationStructure;
    asBuildInfo.scratchData.deviceAddress = scratchBuffer.Impl().GetDeviceAddress();

    commandBuffer->buildAccelerationStructuresKHR({ asBuildInfo }, { as.Impl().ranges.data() });
}

void VkCommandList::Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescriptions)
{
    const auto& srcDesc = src.GetDesc();
    const auto& dstDesc = dst.GetDesc();

    std::vector<::vk::ImageCopy> copyRegions{};

    const ::vk::ImageAspectFlags srcAspectMask = VkTextureUtil::GetFormatAspectFlags(srcDesc.format);
    const ::vk::ImageAspectFlags dstAspectMask = VkTextureUtil::GetFormatAspectFlags(dstDesc.format);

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

void VkCommandList::Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription)
{
    const ::vk::BufferCopy copy{ .srcOffset = bufferCopyDescription.srcOffset,
                                 .dstOffset = bufferCopyDescription.dstOffset,
                                 .size = bufferCopyDescription.byteSize };
    commandBuffer->copyBuffer(src.Impl().GetNativeBuffer(), dst.Impl().GetNativeBuffer(), 1, &copy);
}

void VkCommandList::Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto regions = CommandList_Internal::GetBufferImageCopyFromBufferToImageDescriptions(dst, copyDescriptions);
    commandBuffer->copyBufferToImage(src.Impl().GetNativeBuffer(),
                                     dst.Impl().GetNativeTexture(),
                                     ::vk::ImageLayout::eGeneral,
                                     static_cast<u32>(regions.size()),
                                     regions.data());
}

void VkCommandList::Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto regions = CommandList_Internal::GetBufferImageCopyFromBufferToImageDescriptions(src, copyDescriptions);
    commandBuffer->copyImageToBuffer(src.Impl().GetNativeTexture(),
                                     ::vk::ImageLayout::eGeneral,
                                     dst.Impl().GetNativeBuffer(),
                                     static_cast<u32>(regions.size()),
                                     regions.data());
}

RHIScopedGPUEvent VkCommandList::CreateScopedMarker(const char* label, std::array<float, 3> labelColor)
{
    return { *this, emitGPUScopedEvents, label, labelColor };
}

VkCommandList::VkCommandList(NonNullPtr<VkGPUContext> ctx,
                             ::vk::UniqueCommandPool&& commandPool,
                             ::vk::UniqueCommandBuffer&& commandBuffer,
                             QueueType type)
    : RHICommandListBase{ type }
    , ctx{ ctx }
    , commandPool{ std::move(commandPool) }
    , commandBuffer{ std::move(commandBuffer) }
{
}

} // namespace vex::vk
