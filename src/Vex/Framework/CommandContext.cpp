#include "CommandContext.h"

#include <algorithm>
#include <array>
#include <ranges>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/DrawHelpers.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Framework/Generated/MipGeneration.h>
#include <Vex/Framework/Graphics.h>
#include <Vex/Framework/PipelineStateCache.h>
#include <Vex/Framework/TimestampQueryPool.h>
#include <Vex/Framework/Utility/AccessUtils.h>
#include <Vex/Framework/Utility/ResourceBindingUtils.h>
#include <Vex/Framework/Utility/Validation.h>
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

static RenderTargetState CreateRenderTargetState(const RHIDrawResources& rhiDrawRes)
{
    RenderTargetState rtState;

    for (const RHIRenderTarget& renderTarget : rhiDrawRes.renderTargets)
    {
        rtState.colorFormats.emplace_back(renderTarget.view->GetDesc().format, renderTarget.view->GetDesc().isSRGB);
    }

    if (rhiDrawRes.depthStencil)
    {
        rtState.depthStencilFormat = rhiDrawRes.depthStencil->view->GetDesc().format;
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
                                  const TextureSubresource& subresource)
{
    const TextureDesc& desc = texture.GetDesc();

    ValidationUtil::ValidateTextureClear(desc, subresource, GetQueue());

    FlushBarriers();

    cmdList->ClearTexture(graphics->GetRHITexture(texture.handle),
                          subresource,
                          textureClearValue.value_or(desc.clearValue));
}

void CommandContext::ClearBuffer(const Buffer& buffer, u32 clearValue, const BufferRegion& region)
{
    const BufferDesc& desc = buffer.GetDesc();

    ValidationUtil::ValidateBufferClear(desc, region, GetQueue());

    FlushBarriers();

    cmdList->ClearBuffer(graphics->GetRHIBuffer(buffer.handle), region.Resolve(desc), clearValue);
}

void CommandContext::BeginRendering(const RenderingDesc& renderingDesc)
{
    VEX_CHECK(!currentRenderTargetState, "BeginRendering was called twice without calling EndRendering in between.");

    const RHIDrawResources drawResources = PrepareDrawResources(renderingDesc);

    FlushBarriers();

    cmdList->BeginRendering(drawResources);
    currentRenderTargetState = CommandContext_Internal::CreateRenderTargetState(drawResources);
    isDepthReadOnly = drawResources.depthStencil && drawResources.depthStencil->view->GetDesc().readOnlyDepth;
    isStencilReadOnly = drawResources.depthStencil && drawResources.depthStencil->view->GetDesc().readOnlyStencil;
}

void CommandContext::EndRendering()
{
    VEX_CHECK(currentRenderTargetState, "EndRendering was called without calling BeginRendering beforehand.");

    cmdList->EndRendering();
    currentRenderTargetState.reset();
}

void CommandContext::Draw(const DrawDesc& drawDesc,
                          ConstantBinding constants,
                          u32 vertexCount,
                          u32 instanceCount,
                          u32 vertexOffset,
                          u32 instanceOffset)
{
    CheckViewportAndScissor();

    if (!PrepareDrawCall(drawDesc, constants))
    {
        return;
    }

    // TODO(https://trello.com/c/IGxuLci9): Validate draw vertex count (eg: versus the currently used vertex buffer
    // size)
    cmdList->Draw(vertexCount, instanceCount, vertexOffset, instanceOffset);
}

void CommandContext::DrawIndexed(const DrawDesc& drawDesc,
                                 const IndexBufferBinding& indexBuffer,
                                 ConstantBinding constants,
                                 u32 indexCount,
                                 u32 instanceCount,
                                 u32 indexOffset,
                                 i32 vertexOffset,
                                 u32 instanceOffset)
{
    BindingUtil::ValidateIndexBufferBinding(indexBuffer);
    CheckViewportAndScissor();

    if (!PrepareDrawCall(drawDesc, constants, indexBuffer.format))
    {
        return;
    }

    SetIndexBuffer(indexBuffer);

    // TODO(https://trello.com/c/IGxuLci9): Validate draw index count (eg: versus the currently used index buffer size)
    cmdList->DrawIndexed(indexCount, instanceCount, indexOffset, vertexOffset, instanceOffset);
}

void CommandContext::DrawIndirect()
{
    CheckViewportAndScissor();

    VEX_NOT_YET_IMPLEMENTED();
}

void CommandContext::DrawIndexedIndirect()
{
    CheckViewportAndScissor();

    VEX_NOT_YET_IMPLEMENTED();
}

void CommandContext::Dispatch(const ShaderView& computeShader,
                              const ConstantBinding constants,
                              const std::array<u32, 3> groupCount)
{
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

    // Perform dispatch
    cmdList->Dispatch(groupCount);
}

void CommandContext::DispatchIndirect()
{
    VEX_NOT_YET_IMPLEMENTED();
}

void CommandContext::DispatchMesh(const DispatchMeshDesc& drawDesc,
                                  const std::array<u32, 3>& groupCount,
                                  ConstantBinding constants)
{
    CheckViewportAndScissor();

    if (!PrepareDispatchMeshCall(drawDesc, constants))
    {
        return;
    }

    cmdList->DispatchMesh(groupCount);
}

void CommandContext::TraceRays(const RayTracingShaderCollection& rayTracingShaderCollection,
                               ConstantBinding constants,
                               const TraceRaysDesc& rayTracingArgs)
{
    VEX_CHECK(graphics->rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing),
              "Your GPU does not support ray tracing, unable to dispatch rays!");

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

    cmdList->TraceRays(rayTracingArgs, *pipelineState);
}

void CommandContext::GenerateMips(const Texture& texture, bool isSRGB, const TextureSubresource& subresource)
{
    const TextureDesc& desc = texture.GetDesc();

    VEX_CHECK(subresource.startSlice == 0 && subresource.GetSliceCount(desc) == desc.GetSliceCount(),
              "Mip Generation must take into account all slices.");
    VEX_CHECK(desc.mips > 1,
              "The texture must have more than at least 1 mip in order to have the other mips generated.");
    VEX_CHECK(subresource.GetMipCount(desc) > 1, "You must generate at least one mip (this means having a mip count > 1).");
    VEX_CHECK(subresource.startMip < desc.mips,
              "The startMip index must be smaller than the last mip in order to have the other mips generated.");

    u16 sourceMip = subresource.startMip;
    u16 lastDestMip = sourceMip + subresource.GetMipCount(desc) - 1;

    const bool apiFormatSupportsLinearFiltering =
        graphics->rhi->GetPhysicalDevice().FormatSupportsLinearFiltering(desc.format, isSRGB);
    const bool textureFormatSupportsMipGeneration = FormatUtil::SupportsMipGeneration(desc.format);
    VEX_CHECK(textureFormatSupportsMipGeneration && apiFormatSupportsLinearFiltering,
              "The texture's format must be a valid format for mip generation. Only uncompressed floating point / "
              "normalized color formats are supported.");

    VEX_CHECK(cmdList->GetQueue() != QueueType::Copy,
              "Mip Generation requires a Compute or Graphics command list queue type.");

    FlushBarriers();

    // Apply barrier to the generated mips for ComputeWrite.
    // The barrier is applied only to the mips we are going to write to.
    Barrier(texture,
            Access::ComputeRead,
            Access::ComputeWrite,
            TextureSubresource{
                .startMip = static_cast<u16>(sourceMip + 1),
                .mipCount = static_cast<u16>(lastDestMip - sourceMip),
                .startSlice = subresource.startSlice,
                .sliceCount = subresource.GetSliceCount(desc),
            });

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
        const u32 numMips = 1 + !isLastIteration;

        Uniforms uniforms{
            .linearSamplerHandle = linearSamplerHandle,
            .texelSize = {
                2.0f / width,
                2.0f / height,
                2.0f / depth,
            },
            .sourceMipHandle = GetMipHandle(static_cast<u16>(mip - 1u), TextureUsage::ShaderRead, isSRGB),
            .sourceMipLevel = mip - 1u,
            .numMips = numMips,
            .destinationMip0 = GetMipHandle(mip, TextureUsage::ShaderReadWrite, false),
            .destinationMip1 = !isLastIteration
                                   ? GetMipHandle(static_cast<u16>(mip + 1u), TextureUsage::ShaderReadWrite, false)
                                   : BindlessHandle{},
            .npotFlag = ComputeNPOTFlag(width, height, depth, desc.type == TextureType::Texture3D),
            .convertToSRGB = isSRGB,
            .numChannels = FormatUtil::GetNumChannels(desc.format),
        };

        // For 2D: z = 1
        // For 2DArray: z = number of slices
        // For Cube: z = 6 * faces
        // For CubeArray: z = 6 * faces * numCubes
        // For 3D: z = depth
        u32 dispatchZ = desc.type == TextureType::Texture3D ? depth : desc.GetSliceCount();
        std::array dispatchGroupCount{ (width + 7u) / 8u, (height + 7u) / 8u, dispatchZ };
        Dispatch(shaderKey, ConstantBinding(uniforms), dispatchGroupCount);

        width = std::max(1u, width >> numMips);
        height = std::max(1u, height >> numMips);
        depth = std::max(1u, depth >> numMips);

        Barrier(texture,
                Access::ComputeWrite,
                Access::ComputeRead,
                TextureSubresource{
                    .startMip = mip,
                    .mipCount = static_cast<u16>(numMips),
                    .startSlice = subresource.startSlice,
                    .sliceCount = subresource.GetSliceCount(desc),
                });

        mip += numMips;
    }
}

void CommandContext::Copy(const Texture& source, const Texture& destination)
{
    VEX_CHECK(source.handle != destination.handle, "Cannot copy a texture entirely to itself!");

    ValidationUtil::ValidateSimpleTextureCopy(source.GetDesc(), destination.GetDesc());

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

    FlushBarriers();

    RHIBuffer& sourceRHI = graphics->GetRHIBuffer(source.handle);
    RHIBuffer& destinationRHI = graphics->GetRHIBuffer(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI);
}

void CommandContext::Copy(const Buffer& source, const Buffer& destination, const BufferCopyDesc& bufferCopyDesc)
{
    ValidationUtil::ValidateBufferCopyDesc(source.GetDesc(), destination.GetDesc(), bufferCopyDesc);

    FlushBarriers();

    RHIBuffer& sourceRHI = graphics->GetRHIBuffer(source.handle);
    RHIBuffer& destinationRHI = graphics->GetRHIBuffer(destination.handle);
    cmdList->Copy(sourceRHI, destinationRHI, bufferCopyDesc);
}

void CommandContext::Copy(const Buffer& source, const Texture& destination)
{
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
    for (const auto& copyDesc : bufferToTextureCopyDescriptions)
    {
        ValidationUtil::ValidateBufferTextureCopyDesc(destination.GetDesc(), source.GetDesc(), copyDesc);
    }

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
    const Span uploadData{ data.begin(), data.begin() + uploadByteSize };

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
    const auto& desc = texture.GetDesc();
    for (const auto& region : textureRegions)
    {
        ValidationUtil::ValidateTextureRegion(desc, region);
    }

    // Validate that the upload regions match the raw data passed in.
    u64 packedDataByteSize = TextureUtil::ComputePackedTextureDataByteSize(desc, textureRegions);
    VEX_CHECK(packedData.size_bytes() == packedDataByteSize,
              "Cannot enqueue a data upload: The passed in packed data's size ({}) must be equal to the total texture "
              "size computed from your specified upload regions ({}). Make sure you are correctly uploading the data "
              "you are specifying in your texture regions and that your data is tightly packed (no alignment "
              "per-mip/per-slice/...).",
              packedData.size_bytes(),
              packedDataByteSize);

    // Create aligned staging buffer.
    u64 stagingBufferByteSize = TextureUtil::ComputeAlignedUploadBufferByteSize(desc, textureRegions);
    Buffer stagingBuffer = CreateTemporaryStagingBuffer(desc.name, stagingBufferByteSize);
    RHIBuffer& rhiStagingBuffer = graphics->GetRHIBuffer(stagingBuffer.handle);

    // The staging buffer has to respect the alignment that which Vex uses for uploads.
    // We suppose however that user data is tightly packed.
    Span<byte> stagingBufferData = rhiStagingBuffer.GetMappedData();
    TextureCopyUtil::WriteTextureDataAligned(desc, textureRegions, packedData, stagingBufferData);

    if (textureRegions.empty())
    {
        Copy(stagingBuffer, texture);
    }
    else
    {
        std::vector<BufferTextureCopyDesc> bufferToTexDescs =
            CommandContext_Internal::GetBufferTextureCopyDescFromTextureRegions(desc, textureRegions);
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
    const auto& desc = srcTexture.GetDesc();
    for (const auto& region : textureRegions)
    {
        ValidationUtil::ValidateTextureRegion(desc, region);
    }

    // Create packed readback buffer.
    u64 stagingBufferByteSize = TextureUtil::ComputeAlignedUploadBufferByteSize(desc, textureRegions);
    const BufferDesc readbackBufferDesc =
        BufferDesc::CreateReadbackBufferDesc(desc.name + "_readback", stagingBufferByteSize);
    Buffer stagingBuffer = graphics->CreateBuffer(readbackBufferDesc);

    if (textureRegions.empty())
    {
        Copy(srcTexture, stagingBuffer);
    }
    else
    {
        Copy(srcTexture,
             stagingBuffer,
             CommandContext_Internal::GetBufferTextureCopyDescFromTextureRegions(desc, textureRegions));
    }

    return { stagingBuffer,
             textureRegions,
             desc,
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
                ValidationUtil::ValidateBufferRegion(geometryDesc.indexBufferBinding->buffer.GetDesc(),
                                                     geometryDesc.indexBufferBinding->region);
            }
            VEX_CHECK(geometryDesc.vertexBufferBinding.buffer.GetDesc().usage & BufferUsage::BuildAccelerationStructure,
                      "Vertex buffer binding must have the BuildAccelerationStructure usage to be used as source for "
                      "building a BLAS");
            BindingUtil::ValidateVertexBufferBinding(geometryDesc.vertexBufferBinding);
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
                rhiBLASGeometry.transformBuffer = RHIBufferRange{
                    .buffer = graphics->GetRHIBuffer(transformBuffer.handle),
                    .byteOffset = transformIndex * TransformMatrixSize,
                    .byteSize = TransformMatrixSize,
                    .strideByteSize = TransformMatrixSize,
                };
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
            VEX_CHECK(!blasGeometry.aabbs.empty(), "Cannot build a BLAS with a geometry that has no AABBs...");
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
                .aabbBuffer = RHIBufferRange{
                    .buffer = graphics->GetRHIBuffer(aabbBuffer.handle),
                    .byteOffset = aabbIndex * sizeof(AABB),
                    .byteSize = blasGeometry.aabbs.size() * sizeof(AABB),
                    .strideByteSize = sizeof(AABB),
                },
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
        VEX_CHECK(tlasInstanceDesc.blas.handle.IsValid(), "TLAS instances must have a valid BLAS!");
        RHIAccelerationStructure& rhiBLAS = graphics->GetRHIAccelerationStructure(tlasInstanceDesc.blas.handle);
        VEX_CHECK(rhiBLAS.GetDesc().type == ASType::BottomLevel,
                  "Invalid TLAS instance: Acceleration structure \"{}\" is not a BLAS.",
                  rhiBLAS.GetDesc().name);
        VEX_CHECK(rhiBLAS.IsSetup(),
                  "Invalid TLAS instance: BLAS \"{}\" must be built before the TLAS.",
                  rhiBLAS.GetDesc().name);
        rhiInstances.push_back({
            .instance = tlasInstanceDesc.instance,
            .blas = rhiBLAS,
        });
    }

    RHITLASBuildDesc rhiTLASDesc{ .instances = rhiInstances };

    RHIAccelerationStructure& accelStruct = graphics->GetRHIAccelerationStructure(accelerationStructure.handle);
    std::vector<std::byte> instanceData = accelStruct.GetInstanceBufferData(rhiTLASDesc);

    Buffer instanceBuffer = CreateTemporaryStagingBuffer(accelStruct.GetDesc().name + "_build_tlas_instances",
                                                         instanceData.size(),
                                                         BufferUsage::BuildAccelerationStructure);
    EnqueueDataUpload(instanceBuffer, instanceData);

    rhiTLASDesc.instanceBuffer = &graphics->GetRHIBuffer(instanceBuffer.handle);

    const RHIAccelerationStructureBuildInfo& buildInfo = accelStruct.SetupTLASBuild(rhiTLASDesc);
    Buffer scratchBuffer = CreateTemporaryBuffer({
        .name = accelStruct.GetDesc().name + "_build_tlas_scratch",
        .byteSize = buildInfo.scratchByteSize,
        .usage = BufferUsage::Scratch,
    });

    FlushBarriers();
    cmdList->BuildTLAS(accelStruct,
                       graphics->GetRHIBuffer(scratchBuffer.handle),
                       graphics->GetRHIBuffer(instanceBuffer.handle),
                       rhiTLASDesc);
}

void CommandContext::RestoreState()
{
    cmdList->InvalidatePipelineState();
    cachedInputAssembly = {};
    cachedLayoutBound = {};
    SetDescriptorPool();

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

void CommandContext::Barrier(Texture texture,
                             Flags<Access> before,
                             Flags<Access> after,
                             const TextureSubresource& subresource)
{
    VEX_CHECK(!currentRenderTargetState.has_value(), "Cannot emit a barrier inside a Begin/End rendering call.");
    RHITexture& rhiTexture = graphics->GetRHITexture(texture.handle);

    // Vulkan does not order the image barriers of a single call so they must be split into separate calls.
    if (std::ranges::any_of(pendingTextureBarriers,
                            [&rhiTexture](const RHITextureBarrier& pending)
                            { return &*pending.texture == &rhiTexture; }))
    {
        FlushBarriers();
    }

    const AccessScope src = AccessUtils::GetTextureScope(before, GetQueue());
    const AccessScope dst = AccessUtils::GetTextureScope(after, GetQueue());
    pendingTextureBarriers.push_back({
        .texture = rhiTexture,
        .subresource = subresource,
        .barrier = { .srcSync = src.sync, .dstSync = dst.sync, .srcAccess = src.access, .dstAccess = dst.access },
        .srcLayout = AccessUtils::GetTextureLayout(before),
        .dstLayout = AccessUtils::GetTextureLayout(after),
    });
}

void CommandContext::Barrier(Buffer, Flags<Access> before, Flags<Access> after)
{
    VEX_CHECK(!currentRenderTargetState.has_value(), "Cannot emit a barrier inside a Begin/End rendering call.");
    EnqueueBufferBarrier(AccessUtils::GetBufferScope(before, GetQueue()),
                         AccessUtils::GetBufferScope(after, GetQueue()));
}

void CommandContext::Barrier(AccelerationStructure, Flags<Access> before, Flags<Access> after)
{
    VEX_CHECK(!currentRenderTargetState.has_value(), "Cannot emit a barrier inside a Begin/End rendering call.");
    EnqueueBufferBarrier(AccessUtils::GetAccelerationStructureScope(before, GetQueue()),
                         AccessUtils::GetAccelerationStructureScope(after, GetQueue()));
}

void CommandContext::FlushBarriers()
{
    if (pendingTextureBarriers.empty() && pendingGlobalBarriers.empty())
    {
        return;
    }

    cmdList->EmitBarriers({}, pendingTextureBarriers, pendingGlobalBarriers);

    pendingTextureBarriers.clear();
    pendingGlobalBarriers.clear();
}

void CommandContext::EnqueueGlobalBarrier(const GlobalBarrier& globalBarrier)
{
    pendingGlobalBarriers.push_back(globalBarrier);
}

void CommandContext::EnqueueBufferBarrier(const AccessScope& src, const AccessScope& dst)
{
    // The queue supports none of the accesses on one side, the dependency between submissions already waits on them.
    if (!src.sync || !dst.sync)
    {
        return;
    }

    EnqueueGlobalBarrier({
        .srcSync = src.sync,
        .dstSync = dst.sync,
        .srcAccess = src.access,
        .dstAccess = dst.access,
    });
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

RHIDrawResources CommandContext::PrepareDrawResources(const RenderingDesc& renderingDesc) const
{
    BindingUtil::ValidateRenderingDesc(renderingDesc);
    return ResourceBindingUtils::CollectRHIDrawResources(*graphics,
                                                         renderingDesc.renderTargets,
                                                         renderingDesc.depthStencil);
}

bool CommandContext::PrepareDrawCall(DrawDesc desc,
                                     const ConstantBinding& constants,
                                     std::optional<IndexFormat> indexFormat)
{
    CheckRenderingScope(desc.pixelShader.has_value(), desc.depthStencilState, desc.colorBlendState);
    desc.colorBlendState.attachments.resize(currentRenderTargetState->colorFormats.size());

    // Setup the layout for our pass (must be done before PSO handling).
    SetResourceLayout(CommandListBindPoint::Graphics);
    SetConstants(CommandListBindPoint::Graphics, constants);

    RHIGraphicsPipelineState* pipelineState =
        graphics->psCache->GetGraphicsPipelineState(desc, *currentRenderTargetState, indexFormat);
    if (!pipelineState)
    {
        return false;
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

    return true;
}

bool CommandContext::PrepareDispatchMeshCall(DispatchMeshDesc desc, const ConstantBinding& constants)
{
    CheckRenderingScope(desc.pixelShader.has_value(), desc.depthStencilState, desc.colorBlendState);
    desc.colorBlendState.attachments.resize(currentRenderTargetState->colorFormats.size());

    // Setup the layout for our pass (must be done before PSO handling).
    SetResourceLayout(CommandListBindPoint::Graphics);
    SetConstants(CommandListBindPoint::Graphics, constants);

    RHIGraphicsPipelineState* pipelineState =
        graphics->psCache->GetGraphicsPipelineState(desc, *currentRenderTargetState);
    if (!pipelineState)
    {
        return false;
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

    return true;
}

void CommandContext::CheckRenderingScope(bool hasPixelShader,
                                         const DepthStencilState& depthStencilState,
                                         const ColorBlendState& colorBlendState) const
{
    VEX_CHECK(currentRenderTargetState, "Draws must be recorded between BeginRendering and EndRendering.");
    VEX_CHECK(hasPixelShader || currentRenderTargetState->colorFormats.empty(),
              "Invalid draw: When the pixel shader is absent, no render targets should be provided");

    // DX12 ignores writes to read-only depth and stencil while Vulkan performs them, neither of them report it.
    VEX_CHECK(!isDepthReadOnly || !depthStencilState.depthTestEnabled || !depthStencilState.depthWriteEnabled,
              "Invalid draw: Depth writes are enabled but the depth is read-only or not bound.");
    const auto WritesStencil = [](const DepthStencilState::StencilOpState& state)
    {
        return state.writeMask != 0 && (state.failOp != StencilOp::Keep || state.passOp != StencilOp::Keep ||
                                        state.depthFailOp != StencilOp::Keep);
    };
    VEX_CHECK(!isStencilReadOnly || !depthStencilState.stencilTestEnabled ||
                  (!WritesStencil(depthStencilState.front) && !WritesStencil(depthStencilState.back)),
              "Invalid draw: Stencil writes are enabled but the stencil is read-only or not bound.");

    VEX_ASSERT(colorBlendState.attachments.size() <= currentRenderTargetState->colorFormats.size(),
               "Invalid draw: There are more blend attachments ({}) than render targets ({}).",
               colorBlendState.attachments.size(),
               currentRenderTargetState->colorFormats.size());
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
