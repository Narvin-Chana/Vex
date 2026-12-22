#include "CommandContext.h"

#include <algorithm>
#include <array>
#include <functional>
#include <iterator>
#include <ranges>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/DrawHelpers.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Core/Utility/Visitor.h>
#include <Vex/Framework/Generated/MipGeneration.h>
#include <Vex/Framework/Graphics.h>
#include <Vex/Framework/PipelineStateCache.h>
#include <Vex/Framework/ResourceBindingUtils.h>
#include <Vex/Framework/TimestampQueryPool.h>
#include <Vex/Framework/Validation.h>
#include <VexMacros.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHIObject.h>
#include <Vex/RHI/RHIPhysicalDevice.h>
#include <Vex/RHI/RHIPipelineState.h>
#include <Vex/RHI/RHIResourceLayout.h>
#include <Vex/RHI/RHITexture.h>
#include <Vex/RHI/RHITextureView.h>

namespace vex
{

namespace CommandContext_Internal
{

static std::vector<BufferTextureCopyDesc> GetBufferTextureCopyDescFromTextureRegions(
    const TextureDesc& desc, const Span<const TextureRegion> regions)
{
    // Otherwise we have to translate the TextureRegions to their equivalent BufferTextureCopyDescs.
    std::vector<BufferTextureCopyDesc> copyDescs;
    copyDescs.reserve(regions.size());

    const float bytesPerPixel = TextureUtil::GetPixelByteSizeFromFormat(desc.format);
    u64 stagingBufferOffset = 0;

    for (const TextureRegion& region : regions)
    {
        for (u16 mip = region.subresource.startMip;
             mip < region.subresource.startMip + region.subresource.GetMipCount(desc);
             ++mip)
        {
            for (u32 slice = region.subresource.startSlice;
                 slice < region.subresource.startSlice + region.subresource.GetSliceCount(desc);
                 slice++)
            {
                const u32 mipWidth = region.extent.GetWidth(desc, mip);
                const u32 mipHeight = region.extent.GetHeight(desc, mip);
                const u32 mipDepth = region.extent.GetDepth(desc, mip);

                // Calculate the size of this region in the staging buffer.
                const u32 alignedRowPitch =
                    ByteUtil::AlignUp<u32>(mipWidth * bytesPerPixel, TextureUtil::RowPitchAlignment);
                const u64 regionStagingSize = static_cast<u64>(alignedRowPitch) * mipHeight * mipDepth;

                BufferTextureCopyDesc copyDesc{
                    .bufferRegion = { .byteOffset = stagingBufferOffset, .byteSize = regionStagingSize, },
                    .textureRegion = {
                        .subresource = {
                            .startMip = mip,
                            .mipCount = 1,
                            .startSlice = slice,
                            .sliceCount = 1,
                            .aspect = region.subresource.aspect
                        },
                        .offset = region.offset,
                        .extent = region.extent,
                    },
                };

                copyDescs.push_back(std::move(copyDesc));

                stagingBufferOffset += ByteUtil::AlignUp<u64>(regionStagingSize, TextureUtil::SliceAlignment);
            }

            // Move to next aligned position in staging buffer.
            stagingBufferOffset = ByteUtil::AlignUp<u64>(stagingBufferOffset, TextureUtil::MipAlignment);
        }
    }

    return copyDescs;
}

static BarrierAccess GetBufferReadAccess(BarrierSync syncStage)
{
    switch (syncStage)
    {
    case BarrierSync::Copy:
        return BarrierAccess::CopySource;
    case BarrierSync::BuildAccelerationStructure:
        return BarrierAccess::ShaderRead;
    default:
        return BarrierAccess::MemoryRead;
    }
}

static RenderTargetState CreateRenderTargetState(const RHIDrawResources& rhiDrawRes)
{
    RenderTargetState rtState;

    for (const NonNullPtr<RHITextureView> renderTarget : rhiDrawRes.renderTargets)
    {
        rtState.colorFormats.emplace_back(renderTarget->GetDesc().format, renderTarget->GetDesc().isSRGB);
    }

    if (rhiDrawRes.depthStencil)
    {
        rtState.depthStencilFormat = rhiDrawRes.depthStencil->GetDesc().format;
    }

    return rtState;
}

} // namespace CommandContext_Internal

CommandContext::CommandContext(NonNullPtr<Graphics> graphics, NonNullPtr<RHICommandList> cmdList)
    : graphics(graphics)
    , cmdList(cmdList)
{
    cmdList->Open();
    SetDescriptorPool();
}

CommandContext::CommandContext(CommandContext&&) = default;
CommandContext& CommandContext::operator=(CommandContext&&) = default;

CommandContext::~CommandContext()
{
    VEX_CHECK(!cmdList || !cmdList->IsOpen(),
              "A command context was destroyed while still being open for commands, remember to submit your command "
              "context to the GPU using vex::Graphics::Submit()!");
}

QueueType CommandContext::GetQueue() const
{
    return cmdList->GetQueue();
}

void CommandContext::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
{
    cmdList->SetViewport(x, y, width, height, minDepth, maxDepth);
    currentViewport = { x, y, width, height, minDepth, maxDepth };
}

void CommandContext::SetScissor(i32 x, i32 y, u32 width, u32 height)
{
    cmdList->SetScissor(x, y, width, height);
    currentScissor = { x, y, width, height };
}

void CommandContext::ClearTexture(const Texture& texture,
                                  const std::optional<TextureClearValue>& textureClearValue,
                                  const TextureSubresource& subresource,
                                  Span<const TextureClearRect> clearRects)
{
    const TextureDesc& desc = texture.GetDesc();

    ValidationUtil::ValidateTextureClear(desc, subresource, clearRects);

    RHITexture& rhiTexture = graphics->GetRHITexture(texture.handle);

    const auto [dstSync, dstAccess, dstLayout] = cmdList->GetClearTextureBarrierState(desc, clearRects);
    EnqueueTextureBarrier(texture, subresource, dstSync, dstAccess, dstLayout);
    FlushBarriers();

    // This is a safe cast, textures can only contain one of the two usages (RT/DS).
    const TextureUsage usage =
        static_cast<TextureUsage>((desc.usage & (TextureUsage::RenderTarget | TextureUsage::DepthStencil)).data);

    std::vector<NonNullPtr<RHITextureView>> mipViews;
    if (usage != TextureUsage::None)
    {
        const bool is3D = desc.type == TextureType::Texture3D;
        const u16 endMip = subresource.startMip + subresource.GetMipCount(desc);
        for (u16 mip = subresource.startMip; mip < endMip; ++mip)
        {
            const TextureSubresource mipSubresource{
                .startMip = mip,
                .mipCount = 1,
                .startSlice = is3D ? 0u : subresource.startSlice,
                .sliceCount = is3D ? GTextureAllSlices : subresource.GetSliceCount(desc),
            };
            mipViews.push_back(
                graphics->GetRHIView(texture.handle, TextureViewDesc::Create(desc, mipSubresource, usage)));
        }
    }

    TextureClearValue clearValue = textureClearValue.value_or(desc.clearValue);
    cmdList->ClearTexture(rhiTexture, subresource, usage, mipViews, std::move(clearValue), clearRects);
}

void CommandContext::Draw(const DrawDesc& drawDesc,
                          const DrawResourceBinding& drawBindings,
                          ConstantBinding constants,
                          Span<const ResourceBinding> trackedResources,
                          u32 vertexCount,
                          u32 instanceCount,
                          u32 vertexOffset,
                          u32 instanceOffset)
{
    CheckViewportAndScissor();

    auto drawResources = PrepareDrawCall(drawDesc, drawBindings, constants, trackedResources);
    FlushBarriers();
    if (!drawResources.has_value())
    {
        return;
    }

    cmdList->BeginRendering(*drawResources);
    // TODO(https://trello.com/c/IGxuLci9): Validate draw vertex count (eg: versus the currently used vertex buffer
    // size)
    cmdList->Draw(vertexCount, instanceCount, vertexOffset, instanceOffset);
    cmdList->EndRendering();
}

void CommandContext::DrawIndexed(const DrawDesc& drawDesc,
                                 const DrawIndexedResourceBinding& drawBindings,
                                 ConstantBinding constants,
                                 Span<const ResourceBinding> trackedResources,
                                 u32 indexCount,
                                 u32 instanceCount,
                                 u32 indexOffset,
                                 i32 vertexOffset,
                                 u32 instanceOffset)
{
    BindingUtil::ValidateIndexBufferBinding(drawBindings.indexBuffer);
    CheckViewportAndScissor();

    DrawResourceBinding bindings = { .renderTargets = drawBindings.renderTargets,
                                     .depthStencil = drawBindings.depthStencil };
    auto drawResources =
        PrepareDrawCall(drawDesc, bindings, constants, trackedResources, drawBindings.indexBuffer.format);
    FlushBarriers();
    if (!drawResources.has_value())
    {
        return;
    }

    SetIndexBuffer(drawBindings.indexBuffer);

    cmdList->BeginRendering(*drawResources);
    // TODO(https://trello.com/c/IGxuLci9): Validate draw index count (eg: versus the currently used index buffer size)
    cmdList->DrawIndexed(indexCount, instanceCount, indexOffset, vertexOffset, instanceOffset);
    cmdList->EndRendering();
}

void CommandContext::DrawIndirect()
{
    CheckViewportAndScissor();

    FlushBarriers();
    VEX_NOT_YET_IMPLEMENTED();
}

void CommandContext::DrawIndexedIndirect()
{
    CheckViewportAndScissor();

    FlushBarriers();
    VEX_NOT_YET_IMPLEMENTED();
}

void CommandContext::Dispatch(const ShaderView& computeShader,
                              const ConstantBinding constants,
                              const Span<const ResourceBinding> trackedResources,
                              const std::array<u32, 3> groupCount)
{
    using namespace CommandContext_Internal;

    InferResourceBarriers(BarrierSync::ComputeShader, trackedResources);
    FlushBarriers();

    // Setup the layout for our pass (must be done before PSO handling).
    SetResourceLayout(CommandListBindPoint::Compute);
    SetConstants(CommandListBindPoint::Compute, constants);

    // Register shader and get Pipeline if exists (if not we create it).
    RHIComputePipelineState* pipelineState = graphics->psCache->GetComputePipelineState(computeShader);
    if (!pipelineState)
    {
        return;
    }

    cmdList->SetPipelineState(*pipelineState);

    // Validate dispatch (vs platform/api constraints)
    // graphics->ValidateDispatch(groupCount);

    // Perform dispatch
    cmdList->Dispatch(groupCount);
}

void CommandContext::DispatchIndirect()
{
    VEX_NOT_YET_IMPLEMENTED();
}
void CommandContext::DispatchMesh(const DispatchMeshDesc& drawDesc,
                                  const DrawResourceBinding& drawBindings,
                                  const std::array<u32, 3>& groupCount,
                                  ConstantBinding constants,
                                  Span<const ResourceBinding> trackedResources)
{
    CheckViewportAndScissor();
    auto drawResources = PrepareDispatchMeshCall(drawDesc, drawBindings, constants, trackedResources);
    FlushBarriers();
    if (!drawResources.has_value())
    {
        return;
    }

    cmdList->BeginRendering(*drawResources);
    cmdList->DispatchMesh(groupCount);
    cmdList->EndRendering();
}

void CommandContext::TraceRays(const RayTracingShaderCollection& rayTracingShaderCollection,
                               ConstantBinding constants,
                               Span<const ResourceBinding> trackedResources,
                               const TraceRaysDesc& rayTracingArgs)
{
    VEX_CHECK(graphics->rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing),
              "Your GPU does not support ray tracing, unable to dispatch rays!");

    InferResourceBarriers(BarrierSync::RayTracing, trackedResources);
    FlushBarriers();

    // Setup the layout for our pass (must be done before PSO handling).
    SetResourceLayout(CommandListBindPoint::Compute);
    SetConstants(CommandListBindPoint::Compute, constants);

    RHIRayTracingPipelineState* pipelineState =
        graphics->psCache->GetRayTracingPipelineState(rayTracingShaderCollection);
    if (!pipelineState)
    {
        return;
    }

    cmdList->SetPipelineState(*pipelineState);

    // Validate ray trace (vs platform/api constraints)
    // graphics->ValidateTraceRays(widthHeightDepth);

    cmdList->TraceRays(rayTracingArgs, *pipelineState);
}

void CommandContext::GenerateMips(const TextureBinding& textureBinding)
{
    const Texture& texture = textureBinding.texture;
    const TextureDesc& desc = texture.GetDesc();

    VEX_CHECK(textureBinding.subresource.startSlice == 0 &&
                  textureBinding.subresource.GetSliceCount(desc) == desc.GetSliceCount(),
              "Mip Generation must take into account all slices.");
    VEX_CHECK(desc.mips > 1,
              "The texture must have more than atleast 1 mip in order to have the other mips generated.");
    VEX_CHECK(textureBinding.subresource.GetMipCount(desc) >= 1, "You must generate at least one mip.");
    VEX_CHECK(textureBinding.subresource.startMip < desc.mips,
              "The startMip index must be smaller than the last mip in order to have the other mips generated.");

    u16 sourceMip = textureBinding.subresource.startMip;
    u16 lastDestMip = sourceMip + textureBinding.subresource.GetMipCount(desc) - 1;

    const bool apiFormatSupportsLinearFiltering =
        graphics->rhi->GetPhysicalDevice().FormatSupportsLinearFiltering(desc.format, textureBinding.isSRGB);
    const bool textureFormatSupportsMipGeneration = FormatUtil::SupportsMipGeneration(desc.format);
    VEX_CHECK(textureFormatSupportsMipGeneration && apiFormatSupportsLinearFiltering,
              "The texture's format must be a valid format for mip generation. Only uncompressed floating point / "
              "normalized color formats are supported.");

    VEX_CHECK(cmdList->GetQueue() != QueueType::Copy,
              "Mip Generation requires a Compute or Graphics command list type.");

    // Built-in mip generation is leveraged if supported (and if we're using a graphics command queue).
    // If we want to perform SRGB mip generation, we must do it manually.
    if (graphics->rhi->GetPhysicalDevice().HasCapability(Capability::MipGeneration) &&
        cmdList->GetQueue() == QueueType::Graphics && !textureBinding.isSRGB)
    {
        EnqueueTextureBarrier(texture,
                              { .startMip = sourceMip, .mipCount = 1 },
                              BarrierSync::Blit,
                              BarrierAccess::CopySource,
                              TextureLayout::CopySource);
        EnqueueTextureBarrier(texture,
                              { .startMip = static_cast<u16>(sourceMip + 1), .mipCount = GTextureAllMips },
                              BarrierSync::Blit,
                              BarrierAccess::CopyDest,
                              TextureLayout::CopyDest);
        FlushBarriers();
        cmdList->GenerateMips(graphics->GetRHITexture(texture.handle), textureBinding.subresource);
        return;
    }

    // We have to perform manual mip generation if not supported by the graphics API.

    const TextureViewType mipGenViewType =
        TextureUtil::ResolveViewType(desc,
                                     TextureSubresource{ .startMip = 0, .mipCount = 1 }.Resolve(desc),
                                     TextureUsage::ShaderRead);
    const ShaderView shaderKey =
#if VEX_DX12
        dxil::GetMipGenerationShader(mipGenViewType);
#elif VEX_VULKAN
        spirv::GetMipGenerationShader(mipGenViewType);
#endif

    static auto ComputeNPOTFlag = [](u32 srcWidth, u32 srcHeight, u32 srcDepth, bool is3D) -> u32
    {
        if (!is3D)
        {
            // 2D logic
            bool xRatio = (srcWidth / std::max(1u, srcWidth >> 1)) > 2;
            bool yRatio = (srcHeight / std::max(1u, srcHeight >> 1)) > 2;
            return (xRatio ? 1 : 0) | (yRatio ? 2 : 0);
        }

        // 3D logic
        bool xRatio = (srcWidth / std::max(1u, srcWidth >> 1)) > 2;
        bool yRatio = (srcHeight / std::max(1u, srcHeight >> 1)) > 2;
        bool zRatio = (srcDepth / std::max(1u, srcDepth >> 1)) > 2;
        return (xRatio ? 1 : 0) | (yRatio ? 2 : 0) | (zRatio ? 4 : 0);
    };

    const BindlessHandle linearSamplerHandle =
        graphics->GetBindlessSampler(BindlessTextureSampler::CreateSampler(FilterMode::Linear, AddressMode::Clamp));

    struct Uniforms
    {
        BindlessHandle linearSamplerHandle;
        std::array<float, 3> texelSize;
        BindlessHandle sourceMipHandle;
        u32 sourceMipLevel;
        u32 numMips;
        BindlessHandle destinationMip0;
        BindlessHandle destinationMip1;
        u32 npotFlag;
        u32 convertToSRGB;
        u32 numChannels;
    };

    EnqueueTextureBarrier(texture,
                          { .startMip = sourceMip, .mipCount = 1 },
                          BarrierSync::ComputeShader,
                          BarrierAccess::ShaderRead,
                          TextureLayout::ShaderRead);

    EnqueueTextureBarrier(texture,
                          { .startMip = static_cast<u16>(sourceMip + 1), .mipCount = GTextureAllMips },
                          BarrierSync::ComputeShader,
                          BarrierAccess::ShaderReadWrite,
                          TextureLayout::ShaderReadWrite);

    const auto GetMipHandle = [&texture, &desc](u16 mip, TextureUsage usage, bool isSRGB)
    {
        return texture.GetBindlessView(
            TextureViewDesc::Create(desc, { .startMip = mip, .mipCount = 1 }, usage, isSRGB));
    };

    auto [width, height, depth] = TextureUtil::GetMipSize(desc, sourceMip);
    bool isLastIteration = false;

    for (u16 mip = sourceMip + 1; mip <= lastDestMip;)
    {
        if (mip >= lastDestMip)
        {
            isLastIteration = true;
        }
        std::array<ResourceBinding, 3> bindings{
            TextureBinding{
                .texture = texture,
                .usage = TextureBindingUsage::ShaderRead,
                .isSRGB = textureBinding.isSRGB,
                .subresource = { .startMip = static_cast<u16>(mip - 1u), .mipCount = 1 },
            },
            TextureBinding{
                .texture = texture,
                .usage = TextureBindingUsage::ShaderReadWrite,
                // Cannot have SRGB ShaderReadWrite, we manually perform color space conversion in the shader.
                .isSRGB = false,
                .subresource = { .startMip = mip, .mipCount = 1 },
            },
            TextureBinding{
                .texture = texture,
                .usage = TextureBindingUsage::ShaderReadWrite,
                .isSRGB = false,
                .subresource = { .startMip = static_cast<u16>(mip + 1u), .mipCount = 1 },
            }
        };
        const std::span<const ResourceBinding> activeBindings = std::span(bindings).first(isLastIteration ? 2 : 3);

        Uniforms uniforms{
            .linearSamplerHandle = linearSamplerHandle,
            .texelSize = {
                2.0f / width,
                2.0f / height,
                2.0f / depth,
            },
            .sourceMipHandle =
                GetMipHandle(static_cast<u16>(mip - 1u), TextureUsage::ShaderRead, textureBinding.isSRGB),
            .sourceMipLevel = mip - 1u,
            .numMips = 1u + !isLastIteration,
            .destinationMip0 = GetMipHandle(mip, TextureUsage::ShaderReadWrite, false),
            .destinationMip1 = !isLastIteration
                                   ? GetMipHandle(static_cast<u16>(mip + 1u), TextureUsage::ShaderReadWrite, false)
                                   : BindlessHandle{},
            .npotFlag = ComputeNPOTFlag(width, height, depth, desc.type == TextureType::Texture3D),
            .convertToSRGB = textureBinding.isSRGB,
            .numChannels = FormatUtil::GetNumChannels(desc.format),
        };

        // For 2D: z = 1
        // For 2DArray: z = number of slices
        // For Cube: z = 6 * faces
        // For CubeArray: z = 6 * faces * numCubes
        // For 3D: z = depth
        u32 dispatchZ = desc.type == TextureType::Texture3D ? depth : desc.GetSliceCount();
        std::array dispatchGroupCount{ (width + 7u) / 8u, (height + 7u) / 8u, dispatchZ };
        Dispatch(shaderKey, ConstantBinding(uniforms), activeBindings, dispatchGroupCount);

        width = std::max(1u, width >> (1 + !isLastIteration));
        height = std::max(1u, height >> (1 + !isLastIteration));
        depth = std::max(1u, depth >> (1 + !isLastIteration));

        mip += 1 + !isLastIteration;
    }
}

void CommandContext::Copy(const Texture& source, const Texture& destination)
{
    VEX_CHECK(source.handle != destination.handle, "Cannot copy a texture entirely to itself!");

    ValidationUtil::ValidateSimpleTextureCopy(source.GetDesc(), destination.GetDesc());

    EnqueueTextureBarrier(source,
                          TextureSubresource{},
                          BarrierSync::Copy,
                          BarrierAccess::CopySource,
                          TextureLayout::CopySource);
    EnqueueTextureBarrier(destination,
                          TextureSubresource{},
                          BarrierSync::Copy,
                          BarrierAccess::CopyDest,
                          TextureLayout::CopyDest);
    FlushBarriers();

    RHITexture& sourceRHI = graphics->GetRHITexture(source.handle);
    RHITexture& destinationRHI = graphics->GetRHITexture(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI);
}

void CommandContext::Copy(const Texture& source, const Texture& destination, const TextureCopyDesc& regionMapping)
{
    Copy(source, destination, { &regionMapping, 1 });
}

void CommandContext::Copy(const Texture& source, const Texture& destination, Span<const TextureCopyDesc> regionMappings)
{
    for (auto& mapping : regionMappings)
    {
        ValidationUtil::ValidateTextureCopyDesc(source.GetDesc(), destination.GetDesc(), mapping);
        EnqueueTextureBarrier(source,
                              mapping.srcRegion.subresource,
                              BarrierSync::Copy,
                              BarrierAccess::CopySource,
                              TextureLayout::CopySource);
        EnqueueTextureBarrier(destination,
                              mapping.dstRegion.subresource,
                              BarrierSync::Copy,
                              BarrierAccess::CopyDest,
                              TextureLayout::CopyDest);
    }
    FlushBarriers();

    RHITexture& sourceRHI = graphics->GetRHITexture(source.handle);
    RHITexture& destinationRHI = graphics->GetRHITexture(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI, regionMappings);
}

void CommandContext::Copy(const Buffer& source, const Buffer& destination)
{
    VEX_CHECK(source.handle != destination.handle, "Cannot copy a buffer entirely to itself!");

    ValidationUtil::ValidateSimpleBufferCopy(source.GetDesc(), destination.GetDesc());

    // Waits on previous writes to the source, and previous accesses to the dest.
    SynchronizeBufferAccesses(BarrierSync::Copy, BarrierAccess::CopyDest);
    FlushBarriers();

    RHIBuffer& sourceRHI = graphics->GetRHIBuffer(source.handle);
    RHIBuffer& destinationRHI = graphics->GetRHIBuffer(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI);
}

void CommandContext::Copy(const Buffer& source, const Buffer& destination, const BufferCopyDesc& bufferCopyDesc)
{
    ValidationUtil::ValidateBufferCopyDesc(source.GetDesc(), destination.GetDesc(), bufferCopyDesc);

    // Waits on previous writes to the source, and previous accesses to the dest.
    SynchronizeBufferAccesses(BarrierSync::Copy, BarrierAccess::CopyDest);
    FlushBarriers();

    RHIBuffer& sourceRHI = graphics->GetRHIBuffer(source.handle);
    RHIBuffer& destinationRHI = graphics->GetRHIBuffer(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI, bufferCopyDesc);
}

void CommandContext::Copy(const Buffer& source, const Texture& destination)
{
    // Waits on previous writes to the source.
    SynchronizeBufferAccesses(BarrierSync::Copy);
    // Waits on reads of the dst texture.
    EnqueueTextureBarrier(destination,
                          TextureSubresource{},
                          BarrierSync::Copy,
                          BarrierAccess::CopyDest,
                          TextureLayout::CopyDest);
    FlushBarriers();

    RHIBuffer& sourceRHI = graphics->GetRHIBuffer(source.handle);
    RHITexture& destinationRHI = graphics->GetRHITexture(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI);
}

void CommandContext::Copy(const Buffer& source, const Texture& destination, const BufferTextureCopyDesc& copyDesc)
{
    Copy(source, destination, { &copyDesc, 1 });
}

void CommandContext::Copy(const Buffer& source, const Texture& destination, Span<const BufferTextureCopyDesc> copyDescs)
{
    for (const BufferTextureCopyDesc& copyDesc : copyDescs)
    {
        ValidationUtil::ValidateBufferTextureCopyDesc(source.GetDesc(), destination.GetDesc(), copyDesc);
    }

    // Waits on previous writes to the source.
    SynchronizeBufferAccesses(BarrierSync::Copy);
    for (const BufferTextureCopyDesc& copyDesc : copyDescs)
    {
        // Makes sure that reads of the dest texture subresources are finished.
        EnqueueTextureBarrier(destination,
                              copyDesc.textureRegion.subresource,
                              BarrierSync::Copy,
                              BarrierAccess::CopyDest,
                              TextureLayout::CopyDest);
    }
    FlushBarriers();

    RHIBuffer& sourceRHI = graphics->GetRHIBuffer(source.handle);
    RHITexture& destinationRHI = graphics->GetRHITexture(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI, copyDescs);
}

void CommandContext::Copy(const Texture& source, const Buffer& destination)
{
    Copy(source, destination, BufferTextureCopyDesc::AllMips(source.GetDesc()));
}

void CommandContext::Copy(const Texture& source,
                          const Buffer& destination,
                          Span<const BufferTextureCopyDesc> bufferToTextureCopyDescriptions)
{
    Flags<TextureAspect> aspects;
    for (const auto& copyDesc : bufferToTextureCopyDescriptions)
    {
        ValidationUtil::ValidateBufferTextureCopyDesc(destination.GetDesc(), source.GetDesc(), copyDesc);
        aspects |= copyDesc.textureRegion.subresource.GetAspect(source.GetDesc());
    }

    for (const auto& copyDesc : bufferToTextureCopyDescriptions)
    {
        // Make sure that writes to the source texture regions are finished.
        TextureSubresource regionSubresource = copyDesc.textureRegion.subresource;
        regionSubresource.aspect = aspects;
        EnqueueTextureBarrier(source,
                              regionSubresource,
                              BarrierSync::Copy,
                              BarrierAccess::CopySource,
                              TextureLayout::CopySource);
    }

    // Waits on previous accesses to the dest.
    SynchronizeBufferAccesses(BarrierSync::Copy, BarrierAccess::CopyDest);
    FlushBarriers();

    RHITexture& sourceRHI = graphics->GetRHITexture(source.handle);
    RHIBuffer& destinationRHI = graphics->GetRHIBuffer(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI, bufferToTextureCopyDescriptions);
}

void CommandContext::EnqueueDataUpload(const Buffer& buffer, Span<const byte> data, const BufferRegion& region)
{
    if (region == BufferRegion::FullBuffer())
    {
        // Error out if data does not have the same byte size as the buffer.
        // We prefer an explicit subresource for partial uploads to better diagnose mistakes.
        VEX_CHECK(data.size_bytes() == buffer.GetDesc().byteSize,
                  "Passing in no subresource indicates that a total upload is desired. This is not possible since the "
                  "data passed in has a different size to the actual buffer's byteSize.");
    }

    ValidationUtil::ValidateBufferRegion(buffer.GetDesc(), region);

    const u64 uploadByteSize = region.GetByteSize(buffer.GetDesc());
    VEX_CHECK(data.size_bytes() >= uploadByteSize,
              "Cannot upload to buffer \"{}\": The passed in data ({} bytes) is smaller than the upload region ({} "
              "bytes).",
              buffer.GetDesc().name,
              data.size_bytes(),
              uploadByteSize);
    const Span<const byte> uploadData{ data.begin(), data.begin() + uploadByteSize };

    if (buffer.GetDesc().memoryLocality == ResourceMemoryLocality::CPUWrite)
    {
        RHIBuffer& rhiDestBuffer = graphics->GetRHIBuffer(buffer.handle);
        MappedMemory(rhiDestBuffer.GetMappedData()).WriteData(uploadData, region.byteOffset);
        return;
    }

    Buffer stagingBuffer = CreateTemporaryStagingBuffer(buffer.GetDesc().name, uploadByteSize);

    RHIBuffer& rhiStagingBuffer = graphics->GetRHIBuffer(stagingBuffer.handle);
    MappedMemory(rhiStagingBuffer.GetMappedData()).WriteData(uploadData);

    Copy(stagingBuffer,
         buffer,
         BufferCopyDesc{
             .srcOffset = 0,
             .dstOffset = region.byteOffset,
             .byteSize = uploadByteSize,
         });
}

BufferReadbackContext CommandContext::EnqueueDataReadback(const Buffer& srcBuffer, const BufferRegion& region)
{
    ValidationUtil::ValidateBufferRegion(srcBuffer.GetDesc(), region);

    // Create packed readback buffer.
    const BufferDesc readbackBufferDesc = BufferDesc::CreateReadbackBufferDesc(srcBuffer.GetDesc().name + "_readback",
                                                                               region.GetByteSize(srcBuffer.GetDesc()));
    Buffer stagingBuffer = graphics->CreateBuffer(readbackBufferDesc);

    if (srcBuffer.GetDesc().byteSize == region.GetByteSize(srcBuffer.GetDesc()))
    {
        Copy(srcBuffer, stagingBuffer);
    }
    else
    {
        Copy(srcBuffer, stagingBuffer, BufferCopyDesc{ region.byteOffset, 0, region.GetByteSize(srcBuffer.GetDesc()) });
    }

    return { stagingBuffer,
             *graphics,
             readbackSubmissionTokens.emplace_back(std::make_shared<SyncToken>(GInvalidSyncToken)) };
}

void CommandContext::EnqueueDataUpload(const Texture& texture,
                                       Span<const byte> packedData,
                                       Span<const TextureRegion> textureRegions)
{
    for (const auto& region : textureRegions)
    {
        ValidationUtil::ValidateTextureRegion(texture.GetDesc(), region);
    }

    // Validate that the upload regions match the raw data passed in.
    u64 packedDataByteSize = TextureUtil::ComputePackedTextureDataByteSize(texture.GetDesc(), textureRegions);
    VEX_CHECK(packedData.size_bytes() == packedDataByteSize,
              "Cannot enqueue a data upload: The passed in packed data's size ({}) must be equal to the total texture "
              "size computed from your specified upload regions ({}). Make sure you are correctly uploading the data "
              "you are specifying in your texture regions and that your data is tightly packed (no alignment "
              "per-mip/per-slice/...).",
              packedData.size_bytes(),
              packedDataByteSize);

    // Create aligned staging buffer.
    u64 stagingBufferByteSize = TextureUtil::ComputeAlignedUploadBufferByteSize(texture.GetDesc(), textureRegions);
    Buffer stagingBuffer = CreateTemporaryStagingBuffer(texture.GetDesc().name, stagingBufferByteSize);
    RHIBuffer& rhiStagingBuffer = graphics->GetRHIBuffer(stagingBuffer.handle);

    // The staging buffer has to respect the alignment that which Vex uses for uploads.
    // We suppose however that user data is tightly packed.
    Span<byte> stagingBufferData = rhiStagingBuffer.GetMappedData();
    TextureCopyUtil::WriteTextureDataAligned(texture.GetDesc(), textureRegions, packedData, stagingBufferData);

    if (textureRegions.empty())
    {
        Copy(stagingBuffer, texture);
    }
    else
    {
        std::vector<BufferTextureCopyDesc> bufferToTexDescs =
            CommandContext_Internal::GetBufferTextureCopyDescFromTextureRegions(texture.GetDesc(), textureRegions);
        Copy(stagingBuffer, texture, bufferToTexDescs);
    }
}

void CommandContext::EnqueueDataUpload(const Texture& texture,
                                       Span<const byte> packedData,
                                       const TextureRegion& textureRegion)
{
    EnqueueDataUpload(texture, packedData, { &textureRegion, 1 });
}

TextureReadbackContext CommandContext::EnqueueDataReadback(const Texture& srcTexture,
                                                           Span<const TextureRegion> textureRegions)
{
    for (const auto& region : textureRegions)
    {
        ValidationUtil::ValidateTextureRegion(srcTexture.GetDesc(), region);
    }

    // Create packed readback buffer.
    u64 stagingBufferByteSize = TextureUtil::ComputeAlignedUploadBufferByteSize(srcTexture.GetDesc(), textureRegions);
    const BufferDesc readbackBufferDesc =
        BufferDesc::CreateReadbackBufferDesc(srcTexture.GetDesc().name + "_readback", stagingBufferByteSize);
    Buffer stagingBuffer = graphics->CreateBuffer(readbackBufferDesc);

    if (textureRegions.empty())
    {
        Copy(srcTexture, stagingBuffer);
    }
    else
    {
        Copy(srcTexture,
             stagingBuffer,
             CommandContext_Internal::GetBufferTextureCopyDescFromTextureRegions(srcTexture.GetDesc(), textureRegions));
    }

    return { stagingBuffer,
             textureRegions,
             srcTexture.GetDesc(),
             *graphics,
             readbackSubmissionTokens.emplace_back(std::make_shared<SyncToken>(GInvalidSyncToken)) };
}

TextureReadbackContext CommandContext::EnqueueDataReadback(const Texture& srcTexture,
                                                           const TextureRegion& textureRegion)
{
    return EnqueueDataReadback(srcTexture, { &textureRegion, 1 });
}

void CommandContext::BuildBLAS(const AccelerationStructure& accelerationStructure, const BLASBuildDesc& desc)
{
    VEX_CHECK(graphics->rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing),
              "Your GPU does not support ray tracing, unable to build BLAS!");
    VEX_CHECK(accelerationStructure.handle.IsValid(), "Provided acceleration structure must be valid!");
    VEX_CHECK(accelerationStructure.GetDesc().type == ASType::BottomLevel,
              "BuildBLAS only accepts bottom level acceleration structures...");
    VEX_CHECK(!graphics->GetRHIAccelerationStructure(accelerationStructure.handle).IsSetup(),
              "Acceleration structure \"{}\" was already built, rebuilding a BLAS is not supported yet.",
              accelerationStructure.GetDesc().name);
    VEX_CHECK(!desc.geometry.empty(), "Cannot build an empty BLAS...");

    std::vector<RHIBLASGeometryDesc> rhiBLASGeometryDescs;
    rhiBLASGeometryDescs.reserve(desc.geometry.size());

    if (desc.type == ASGeometryType::Triangles)
    {
        for (const BLASGeometryDesc& geometryDesc : desc.geometry)
        {
            if (geometryDesc.indexBufferBinding)
            {
                VEX_CHECK(
                    geometryDesc.indexBufferBinding->buffer.GetDesc().usage & BufferUsage::BuildAccelerationStructure,
                    "Index buffer binding must have the BuildAccelerationStructure usage to be used as source "
                    "for building a BLAS");
            }
            VEX_CHECK(geometryDesc.vertexBufferBinding.buffer.GetDesc().usage & BufferUsage::BuildAccelerationStructure,
                      "Vertex buffer binding must have the BuildAccelerationStructure usage to be used as source for "
                      "building a BLAS");
        }

        // Upload all the transforms into one GPU/ staging buffer.
        std::vector<std::array<float, 3 * 4>> transformsToUpload;
        // Conservative allocation.
        transformsToUpload.reserve(desc.geometry.size());
        for (const BLASGeometryDesc& blasGeometry : desc.geometry)
        {
            if (blasGeometry.transform.has_value())
            {
                transformsToUpload.push_back(*blasGeometry.transform);
            }
        }

        static constexpr u64 TransformMatrixSize = sizeof(float) * 3 * 4;

        // Upload transform data.
        Buffer transformBuffer;
        if (!transformsToUpload.empty())
        {
            transformBuffer = CreateTemporaryStagingBuffer(
                graphics->GetRHIAccelerationStructure(accelerationStructure.handle).GetDesc().name +
                    "_build_blas_transforms",
                transformsToUpload.size() * TransformMatrixSize,
                BufferUsage::BuildAccelerationStructure);

            MappedMemory mappedMemory = graphics->MapResource(transformBuffer);
            mappedMemory.WriteData(std::as_bytes(std::span(transformsToUpload)));
        }

        u32 transformIndex = 0;
        for (const BLASGeometryDesc& blasGeometry : desc.geometry)
        {
            // TODO(https://trello.com/c/srGndUSP): Handle other vertex formats, this should be cross-referenced
            // with Vulkan to make sure only formats supported by both APIs are accepted.
            static bool warnVertexStride = true;
            if (warnVertexStride && blasGeometry.vertexBufferBinding.strideByteSize > sizeof(float) * 3)
            {
                VEX_LOG(
                    Warning,
                    "Vex currently does not support acceleration structure geometry whose vertices have a format "
                    "different to 12 bytes (RGB32). Your vertex buffer binding has a different stride than this, this "
                    "is ok as long as the user is aware that elements outside the first 12 bytes will be ignored. This "
                    "warning will only be logged once.");
                warnVertexStride = false;
            }

            VEX_ASSERT(blasGeometry.vertexBufferBinding.strideByteSize >= sizeof(float) * 3,
                       "Vex currently does not support acceleration structure geometry whose vertices have a stride "
                       "smaller than 12 bytes.");

            RHIBLASGeometryDesc rhiBLASGeometry{
                .vertexBuffer = ResourceBindingUtils::GetBufferRange(*graphics, blasGeometry.vertexBufferBinding),
                .flags = blasGeometry.flags,
            };

            if (blasGeometry.indexBufferBinding.has_value())
            {
                VEX_CHECK(blasGeometry.indexBufferBinding->format == IndexFormat::U32,
                          "Vex only supports 32bit index types (for now)...");
                rhiBLASGeometry.indexBuffer =
                    ResourceBindingUtils::GetBufferRange(*graphics, *blasGeometry.indexBufferBinding);
                rhiBLASGeometry.indexFormat = blasGeometry.indexBufferBinding->format;
            }

            if (blasGeometry.transform.has_value())
            {
                rhiBLASGeometry.transformBuffer = ResourceBindingUtils::GetBufferRange(
                    *graphics,
                    BufferBinding::CreateStructured(transformBuffer, TransformMatrixSize, transformIndex, 1u));
                ++transformIndex;
            }

            rhiBLASGeometryDescs.push_back(std::move(rhiBLASGeometry));
        }
    }
    else if (desc.type == ASGeometryType::AABBs)
    {
        // Upload all the AABBs into one GPU/ staging buffer.
        std::vector<AABB> aabbsToUpload;
        // Conservative allocation.
        aabbsToUpload.reserve(desc.geometry.size());
        for (const BLASGeometryDesc& blasGeometry : desc.geometry)
        {
            for (const AABB& aabb : blasGeometry.aabbs)
            {
                aabbsToUpload.push_back(aabb);
            }
        }

        // Upload AABB data.
        Buffer aabbBuffer;
        if (!aabbsToUpload.empty())
        {
            aabbBuffer = CreateTemporaryStagingBuffer(
                graphics->GetRHIAccelerationStructure(accelerationStructure.handle).GetDesc().name + "_build_blas_aabb",
                aabbsToUpload.size() * sizeof(AABB),
                BufferUsage::BuildAccelerationStructure);

            MappedMemory mappedMemory = graphics->MapResource(aabbBuffer);
            mappedMemory.WriteData(std::as_bytes(std::span(aabbsToUpload)));
        }

        u32 aabbIndex = 0;
        for (const BLASGeometryDesc& blasGeometry : desc.geometry)
        {
            RHIBLASGeometryDesc rhiBLASGeometry{
                .aabbBuffer = ResourceBindingUtils::GetBufferRange(
                    *graphics,
                    BufferBinding::CreateStructured<AABB>(aabbBuffer, aabbIndex, blasGeometry.aabbs.size())),
                .flags = blasGeometry.flags,
            };
            aabbIndex += blasGeometry.aabbs.size();
            rhiBLASGeometryDescs.push_back(std::move(rhiBLASGeometry));
        }
    }
    else
    {
        VEX_CHECK(false, "Invalid geometry type passed for BLAS building...You must use either AABB or triangles.");
    }

    const RHIAccelerationStructureBuildInfo& buildInfo =
        graphics->GetRHIAccelerationStructure(accelerationStructure.handle)
            .SetupBLASBuild(RHIBLASBuildDesc{ .type = desc.type, .geometries = rhiBLASGeometryDescs });

    BufferDesc scratchBufferDesc{
        .name =
            graphics->GetRHIAccelerationStructure(accelerationStructure.handle).GetDesc().name + "_build_blas_scratch",
        .byteSize = buildInfo.scratchByteSize,
        .usage = BufferUsage::Scratch,
    };
    Buffer scratchBuffer = CreateTemporaryBuffer(scratchBufferDesc);

    SynchronizeBufferAccesses(BarrierSync::BuildAccelerationStructure, BarrierAccess::AccelerationStructureWrite);
    FlushBarriers();
    cmdList->BuildBLAS(graphics->GetRHIAccelerationStructure(accelerationStructure.handle),
                       graphics->GetRHIBuffer(scratchBuffer.handle));
}

void CommandContext::BuildTLAS(const AccelerationStructure& accelerationStructure, const TLASBuildDesc& desc)
{
    VEX_CHECK(graphics->rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing),
              "Your GPU does not support ray tracing, unable to build TLAS!");
    VEX_CHECK(accelerationStructure.handle.IsValid(), "Provided acceleration structure must be valid!");
    VEX_CHECK(accelerationStructure.GetDesc().type == ASType::TopLevel,
              "BuildTLAS only accepts top level acceleration structures...");
    VEX_CHECK(!graphics->GetRHIAccelerationStructure(accelerationStructure.handle).IsSetup(),
              "Acceleration structure \"{}\" was already built, rebuilding a TLAS is not supported yet.",
              accelerationStructure.GetDesc().name);
    VEX_CHECK(!desc.instances.empty(), "Cannot build an empty TLAS...");

    std::vector<RHITLASInstanceDesc> rhiInstances;
    rhiInstances.reserve(desc.instances.size());
    for (const TLASInstanceDesc& tlasInstanceDesc : desc.instances)
    {
        rhiInstances.push_back({
            .instance = tlasInstanceDesc.instance,
            .blas = graphics->GetRHIAccelerationStructure(tlasInstanceDesc.blas.handle),
        });
    }

    RHITLASBuildDesc rhiTLASDesc{ .instances = rhiInstances };

    RHIAccelerationStructure& accelStruct = graphics->GetRHIAccelerationStructure(accelerationStructure.handle);
    std::vector<std::byte> instanceData = accelStruct.GetInstanceBufferData(rhiTLASDesc);

    Buffer instanceBuffer = CreateTemporaryBuffer({
        .name = accelStruct.GetDesc().name + "_build_tlas_instances",
        .byteSize = instanceData.size(),
        .usage = BufferUsage::BuildAccelerationStructure,
    });
    EnqueueDataUpload(instanceBuffer, instanceData);

    rhiTLASDesc.instanceBuffer = &graphics->GetRHIBuffer(instanceBuffer.handle);

    const RHIAccelerationStructureBuildInfo& buildInfo = accelStruct.SetupTLASBuild(rhiTLASDesc);
    Buffer scratchBuffer = CreateTemporaryBuffer({
        .name = accelStruct.GetDesc().name + "_build_tlas_scratch",
        .byteSize = buildInfo.scratchByteSize,
        .usage = BufferUsage::Scratch,
    });

    SynchronizeBufferAccesses(BarrierSync::BuildAccelerationStructure, BarrierAccess::AccelerationStructureWrite);
    FlushBarriers();
    cmdList->BuildTLAS(accelStruct,
                       graphics->GetRHIBuffer(scratchBuffer.handle),
                       graphics->GetRHIBuffer(instanceBuffer.handle),
                       rhiTLASDesc);
}

void CommandContext::ExecuteInDrawContext(const DrawResourceBinding& drawBindings,
                                          Span<const ResourceBinding> trackedResources,
                                          const std::function<void()>& callback)
{
    BindingUtil::ValidateDrawResourceBindings(drawBindings, true);
    InferResourceBarriers(BarrierSync::AllGraphics, trackedResources);
    BarrierDrawResources(drawBindings, nullptr);

    RHIDrawResources drawResources =
        ResourceBindingUtils::CollectRHIDrawResources(*graphics, drawBindings.renderTargets, drawBindings.depthStencil);
    FlushBarriers();
    cmdList->BeginRendering(drawResources);
    callback();
    cmdList->EndRendering();

    // Reset cached states as the callback could have changed the pipeline.
    cmdList->InvalidatePipelineState();
    cachedInputAssembly = {};
    cachedLayoutBound = {};
    SetDescriptorPool();

    // The callback could also have changed the viewport and scissor.
    if (currentViewport)
    {
        const auto [x, y, width, height, minDepth, maxDepth] = *currentViewport;
        cmdList->SetViewport(x, y, width, height, minDepth, maxDepth);
    }
    if (currentScissor)
    {
        const auto [x, y, width, height] = *currentScissor;
        cmdList->SetScissor(x, y, width, height);
    }
}

QueryHandle CommandContext::BeginTimestampQuery()
{
    const QueryHandle handle = graphics->queryPool->BeginQuery(*cmdList);
    timestampQueries.push_back(handle);
    return handle;
}

void CommandContext::EndTimestampQuery(QueryHandle handle)
{
    graphics->queryPool->EndQuery(*cmdList, handle);
}

ScopedGPUEvent CommandContext::CreateScopedGPUEvent(const char* markerLabel, std::array<float, 3> color)
{
    VEX_CHECK(cmdList->IsOpen(), "Cannot create a scoped GPU Event with a closed command context.");
    return { *cmdList, markerLabel, color };
}

void CommandContext::DestroyResourceAfterExecution(const Buffer& buffer)
{
    temporaryBuffers.emplace_back(buffer);
}

void CommandContext::DestroyResourceAfterExecution(const Texture& texture)
{
    temporaryTextures.emplace_back(texture);
}

void CommandContext::DestroyResourceAfterExecution(const AccelerationStructure& as)
{
    temporaryAccelerationStructures.emplace_back(as);
}

void CommandContext::Barrier(const Buffer&, BarrierAccess access)
{
    EnqueueGlobalBarrier({
        .srcSync = BarrierSync::AllCommands,
        .dstSync = BarrierSync::AllCommands,
        .srcAccess = BarrierAccess::MemoryWrite,
        .dstAccess = access,
    });
}

void CommandContext::Barrier(const Texture& texture, BarrierAccess access, const TextureSubresource& subresource)
{
    EnqueueTextureBarrier(texture, subresource, BarrierSync::AllCommands, access, AccessToTextureLayout(access));
}

void CommandContext::Barrier(const AccelerationStructure& as, BarrierAccess access)
{
    VEX_CHECK(access == BarrierAccess::AccelerationStructureRead || access == BarrierAccess::AccelerationStructureWrite,
              "An acceleration structure can only have Acceleration structure accesses.");
    EnqueueGlobalBarrier({
        .srcSync = BarrierSync::BuildAccelerationStructure,
        .dstSync = BarrierSync::AllCommands,
        .srcAccess = BarrierAccess::AccelerationStructureWrite,
        .dstAccess = access,
    });
}

TextureStateMap& CommandContext::GetOrFetchTextureState(TextureHandle handle)
{
    auto [it, inserted] = textureStates.try_emplace(handle, TextureStateMap{});
    if (inserted)
    {
        it->second.SetUniform(TextureState{ .sync = BarrierSync::None,
                                            .access = BarrierAccess::NoAccess,
                                            .layout = TextureLayout::Common });
    }
    return it->second;
}

void CommandContext::FlushBarriers()
{
    if (pendingBufferBarriers.empty() && pendingTextureBarriers.empty() && pendingGlobalBarriers.empty())
    {
        return;
    }

    cmdList->EmitBarriers(pendingBufferBarriers, pendingTextureBarriers, pendingGlobalBarriers);

    pendingBufferBarriers.clear();
    pendingTextureBarriers.clear();
    pendingGlobalBarriers.clear();
}

void CommandContext::EnqueueTextureBarrier(const Texture& texture,
                                           const TextureSubresource& subresource,
                                           BarrierSync dstSync,
                                           BarrierAccess dstAccess,
                                           TextureLayout dstLayout)
{
    TextureStateMap& textureStateMap = GetOrFetchTextureState(texture.handle);
    RHITexture& rhiTexture = graphics->GetRHITexture(texture.handle);
    // Iterate on subresource sections which have the same source state.
    textureStateMap.ForEachStateSection(texture.GetDesc(),
                                        subresource,
                                        [&](const TextureSubresource& section, TextureState srcState)
                                        {
                                            RHITextureBarrier barrier{
                                                .texture = rhiTexture,
                                                .subresource = section,
                                                .barrier = { .srcSync = srcState.sync,
                                                             .dstSync = dstSync,
                                                             .srcAccess = srcState.access,
                                                             .dstAccess = dstAccess },
                                                .srcLayout = srcState.layout,
                                                .dstLayout = dstLayout,
                                            };

                                            const bool sameState = srcState.sync == dstSync &&
                                                                   srcState.access == dstAccess &&
                                                                   srcState.layout == dstLayout;

                                            const bool isDstWriteAccess = IsWriteAccess(dstAccess);

                                            // Already in the right state, nothing to do. If the dest is a write, we
                                            // still have to add the barrier though to avoid Write-After-Write hazards.
                                            if (sameState && !isDstWriteAccess)
                                            {
                                                return;
                                            }

                                            // Have to add all resources to the touched textures list, as DX12 could
                                            // require a resource layout transition (even when read<->read is
                                            // occurring).
                                            touchedTextures.insert(texture);

                                            pendingTextureBarriers.push_back(std::move(barrier));
                                        });

    // Set the new state in the texture state map, no matter the previous codepath we end up with the entire passed in
    // subresource in a uniform state.
    textureStateMap.Set(texture.GetDesc(),
                        subresource,
                        TextureState{
                            .sync = dstSync,
                            .access = dstAccess,
                            .layout = dstLayout,
                        });
}

void CommandContext::EnqueueGlobalBarrier(const GlobalBarrier& globalBarrier)
{
    pendingGlobalBarriers.push_back(globalBarrier);
}

void CommandContext::SynchronizeBufferAccesses(BarrierSync syncStage,
                                               BarrierAccess writeAccess,
                                               bool readsAccelerationStructure)
{
    const u64 stage = std::to_underlying(syncStage);
    const bool isWrite = writeAccess != BarrierAccess::NoAccess;
    const bool needsAccelerationStructureSync = readsAccelerationStructure ||
                                                syncStage == BarrierSync::BuildAccelerationStructure ||
                                                syncStage == BarrierSync::RayTracing;
    // Read after write: only the first access from each stage needs to wait.
    // Operations that write already wait on all previous work (see below), so also make previous writes visible to what
    // they read. This is required to read back a buffer that was written by an untracked access.
    if (!bufferWriteSyncedStages.test(stage) || isWrite)
    {
        EnqueueGlobalBarrier({
            .srcSync = BarrierSync::AllCommands,
            .dstSync = syncStage,
            .srcAccess = BarrierAccess::MemoryWrite,
            .dstAccess = CommandContext_Internal::GetBufferReadAccess(syncStage),
        });
        bufferWriteSyncedStages.set(stage);
    }
    if (needsAccelerationStructureSync && !accelerationStructureSyncedStages.test(stage))
    {
        EnqueueGlobalBarrier({
            .srcSync = BarrierSync::AllCommands,
            .dstSync = syncStage,
            .srcAccess = BarrierAccess::AccelerationStructureWrite,
            .dstAccess = BarrierAccess::AccelerationStructureRead,
        });
        accelerationStructureSyncedStages.set(stage);
    }

    // Write after read/write: always wait on all previous work, then every stage must wait on this new write.
    if (isWrite)
    {
        EnqueueGlobalBarrier({
            .srcSync = BarrierSync::AllCommands,
            .dstSync = syncStage,
            .srcAccess = BarrierAccess::MemoryRead,
            .dstAccess = writeAccess,
        });
        bufferWriteSyncedStages.reset();
        accelerationStructureSyncedStages.reset();
    }
}

void CommandContext::InferResourceBarriers(BarrierSync syncStage, Span<const ResourceBinding> resources)
{
    bool writesBuffers = false;
    bool readsAccelerationStructures = false;
    for (const auto& rb : resources)
    {
        std::visit(
            Visitor{
                [&writesBuffers](const BufferBinding& bufferBinding)
                {
                    using enum BufferBindingUsage;
                    // Buffer reads need no tracking, only writes have to be synchronized.
                    writesBuffers |=
                        bufferBinding.usage == RWStructuredBuffer || bufferBinding.usage == RWByteAddressBuffer;
                },
                [this, syncStage](const TextureBinding& texBinding)
                {
                    using enum TextureBindingUsage;
                    BarrierAccess access;
                    TextureLayout layout;
                    switch (texBinding.usage)
                    {
                    case ShaderRead:
                        access = BarrierAccess::ShaderRead;
                        layout = TextureLayout::ShaderRead;
                        break;
                    case ShaderReadWrite:
                        access = BarrierAccess::ShaderReadWrite;
                        layout = TextureLayout::ShaderReadWrite;
                        break;
                    default:
                        VEX_LOG(Fatal, "Invalid usage for texture binding {}...", texBinding.texture.GetDesc().name);
                    }

                    EnqueueTextureBarrier(texBinding.texture, texBinding.subresource, syncStage, access, layout);
                },
                [&readsAccelerationStructures]([[maybe_unused]] const AccelerationStructureBinding& asBinding)
                { readsAccelerationStructures = true; } },
            rb.binding);
    }

    SynchronizeBufferAccesses(syncStage,
                              writesBuffers ? BarrierAccess::ShaderReadWrite : BarrierAccess::NoAccess,
                              readsAccelerationStructures);
}

Buffer CommandContext::CreateTemporaryStagingBuffer(const std::string& name,
                                                    u64 byteSize,
                                                    Flags<BufferUsage> additionalUsages)
{
    const Buffer stagingBuffer =
        graphics->CreateBuffer(BufferDesc::CreateStagingBufferDesc(name + "_staging", byteSize, additionalUsages));
    // Schedule a cleanup of the staging buffer.
    temporaryBuffers.push_back(stagingBuffer);
    return stagingBuffer;
}

Buffer CommandContext::CreateTemporaryBuffer(const BufferDesc& desc)
{
    const Buffer buf = graphics->CreateBuffer(desc);
    // Schedule a cleanup of the buffer.
    temporaryBuffers.push_back(buf);
    return buf;
}

std::optional<RHIDrawResources> CommandContext::PrepareDrawCall(DrawDesc desc,
                                                                const DrawResourceBinding& drawBindings,
                                                                const ConstantBinding constants,
                                                                Span<const ResourceBinding> trackedResources,
                                                                std::optional<IndexFormat> indexFormat)
{
    BindingUtil::ValidateDrawResourceBindings(drawBindings, desc.pixelShader.has_value());
    InferResourceBarriers(BarrierSync::AllGraphics, trackedResources);
    BarrierDrawResources(drawBindings, &desc.depthStencilState);

    RHIDrawResources drawResources =
        ResourceBindingUtils::CollectRHIDrawResources(*graphics, drawBindings.renderTargets, drawBindings.depthStencil);
    desc.colorBlendState.attachments.resize(drawResources.renderTargets.size());

    RenderTargetState renderTargetState = CommandContext_Internal::CreateRenderTargetState(drawResources);

    // Setup the layout for our pass (must be done before PSO handling).
    SetResourceLayout(CommandListBindPoint::Graphics);
    SetConstants(CommandListBindPoint::Graphics, constants);

    RHIGraphicsPipelineState* pipelineState =
        graphics->psCache->GetGraphicsPipelineState(desc, renderTargetState, indexFormat);
    if (!pipelineState)
    {
        return std::nullopt;
    }

    cmdList->SetPipelineState(*pipelineState);

    if (!cachedInputAssembly || desc.inputAssembly != cachedInputAssembly)
    {
        cmdList->SetInputAssembly(desc.inputAssembly);
        cachedInputAssembly = desc.inputAssembly;
    }

    cmdList->SetBlendConstants(desc.dynamicState.blendConstants);
    ValidationUtil::ValidateStencilReference(desc.dynamicState.frontStencilReference,
                                             desc.dynamicState.backStencilReference,
                                             graphics->rhi->GetPhysicalDevice());
    cmdList->SetStencilReference(desc.dynamicState.frontStencilReference, desc.dynamicState.backStencilReference);
    if (desc.depthStencilState.depthBoundsTestEnabled)
    {
        cmdList->SetDepthBounds(desc.dynamicState.minDepthBounds, desc.dynamicState.maxDepthBounds);
    }

    return drawResources;
}

std::optional<RHIDrawResources> CommandContext::PrepareDispatchMeshCall(DispatchMeshDesc desc,
                                                                        const DrawResourceBinding& drawBindings,
                                                                        ConstantBinding constants,
                                                                        Span<const ResourceBinding> trackedResources)
{
    BindingUtil::ValidateDrawResourceBindings(drawBindings, desc.pixelShader.has_value());
    InferResourceBarriers(BarrierSync::AllGraphics, trackedResources);
    BarrierDrawResources(drawBindings, &desc.depthStencilState);

    RHIDrawResources drawResources =
        ResourceBindingUtils::CollectRHIDrawResources(*graphics, drawBindings.renderTargets, drawBindings.depthStencil);
    desc.colorBlendState.attachments.resize(drawResources.renderTargets.size());

    RenderTargetState renderTargetState = CommandContext_Internal::CreateRenderTargetState(drawResources);

    // Setup the layout for our pass (must be done before PSO handling).
    SetResourceLayout(CommandListBindPoint::Graphics);
    SetConstants(CommandListBindPoint::Graphics, constants);

    RHIGraphicsPipelineState* pipelineState = graphics->psCache->GetGraphicsPipelineState(desc, renderTargetState);
    if (!pipelineState)
    {
        return std::nullopt;
    }

    cmdList->SetPipelineState(*pipelineState);

    cmdList->SetBlendConstants(desc.dynamicState.blendConstants);
    ValidationUtil::ValidateStencilReference(desc.dynamicState.frontStencilReference,
                                             desc.dynamicState.backStencilReference,
                                             graphics->rhi->GetPhysicalDevice());
    cmdList->SetStencilReference(desc.dynamicState.frontStencilReference, desc.dynamicState.backStencilReference);
    if (desc.depthStencilState.depthBoundsTestEnabled)
    {
        cmdList->SetDepthBounds(desc.dynamicState.minDepthBounds, desc.dynamicState.maxDepthBounds);
    }

    return drawResources;
}

void CommandContext::BarrierDrawResources(const DrawResourceBinding& drawBindings,
                                          const DepthStencilState* depthStencilState)
{
    // Transition RTs/DepthStencil
    for (const auto& rt : drawBindings.renderTargets)
    {
        EnqueueTextureBarrier(rt.texture,
                              rt.GetSubresourceForBarrier(),
                              BarrierSync::RenderTarget,
                              BarrierAccess::RenderTarget,
                              TextureLayout::RenderTarget);
    }
    if (drawBindings.depthStencil)
    {
        // Use the draw desc (we use it to deduce the strictest access/layout the barrier needs).
        // If no draw desc was passed, we use the most conservative access/layout.
        BarrierAccess depthAccess;
        if (depthStencilState && !depthStencilState->depthWriteEnabled)
        {
            depthAccess = BarrierAccess::DepthStencilRead;
        }
        else
        {
            depthAccess = !depthStencilState || depthStencilState->depthTestEnabled
                              ? BarrierAccess::DepthStencilReadWrite
                              : BarrierAccess::DepthStencilWrite;
        }
        const TextureLayout depthLayout = !depthStencilState || depthStencilState->depthWriteEnabled
                                              ? TextureLayout::DepthStencilWrite
                                              : TextureLayout::DepthStencilRead;

        EnqueueTextureBarrier(drawBindings.depthStencil->texture,
                              drawBindings.depthStencil->GetSubresourceForBarrier(),
                              BarrierSync::DepthStencil,
                              depthAccess,
                              depthLayout);
    }
}

void CommandContext::CheckViewportAndScissor() const
{
    // Graphics APIs require the viewport and scissor rect to be initialized before performing Graphics-Queue related
    // operations. Keep track of this so that the user doesn't forget. We do not want to set it automatically since
    // using the present texture's size is imprecise due to window resize being possible (additionally the user might
    // not be using a swapchain).
    VEX_CHECK(currentViewport.has_value(),
              "No viewport was set! Remember to call CommandContext::SetViewport before performing a draw call!");
    VEX_CHECK(currentScissor.has_value(),
              "No scissor rect was set! Remember to call CommandContext::SetScissor before performing a draw call!");
}

void CommandContext::SetIndexBuffer(const IndexBufferBinding& indexBuffer) const
{
    cmdList->SetIndexBuffer(ResourceBindingUtils::GetBufferRange(*graphics, indexBuffer), indexBuffer.format);
}

void CommandContext::SetDescriptorPool() const
{
    if (cmdList->GetQueue() == QueueTypes::Copy)
    {
        return;
    }
    cmdList->SetDescriptorPool(graphics->rhi->GetDescriptorPool(), graphics->rhi->GetResourceLayout());
}

void CommandContext::SetResourceLayout(CommandListBindPoint bindPoint)
{
    RHIResourceLayout& resourceLayout = graphics->rhi->GetResourceLayout();
    bool& bound = cachedLayoutBound[std::to_underlying(bindPoint)];
    if (!bound)
    {
        cmdList->SetLayout(bindPoint, resourceLayout);
        bound = true;
    }
}

void CommandContext::SetConstants(CommandListBindPoint bindPoint, const ConstantBinding& constants) const
{
    const Span<const byte> data =
        constants.GetDataChecked(graphics->rhi->GetPhysicalDevice().GetMaxLocalConstantsByteSize());
    if (data.size_bytes() % sizeof(u32) == 0)
    {
        cmdList->SetConstants(bindPoint, data);
        return;
    }

    // Graphics APIs set local constants in 4 byte units, so we pad the data with zeros up to the next multiple of 4.
    const u64 alignedSize = ByteUtil::AlignUp<u64>(data.size_bytes(), sizeof(u32));
    std::array<byte, GMaxTheoreticalLocalConstantsByteSize> paddedData{};
    std::memcpy(paddedData.data(), data.data(), data.size_bytes());
    cmdList->SetConstants(bindPoint, std::span(paddedData.data(), alignedSize));
}

ScopedGPUEvent::ScopedGPUEvent(RHICommandList& commandList, const char* label, std::array<float, 3> color)
    : commandList{ commandList }
{
    commandList.BeginEvent(label, color);
}

ScopedGPUEvent::~ScopedGPUEvent()
{
    commandList.EndEvent();
}

} // namespace vex
