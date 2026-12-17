#include "DX12CommandList.h"

#include <optional>

#include <WinPixEventRuntime/pix3.h>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/Algorithms.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <VexMacros.h>

#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/Texture.h>

#include <Vex/RHI/DX12/DX12AccelerationStructure.h>
#include <Vex/RHI/DX12/DX12Barrier.h>
#include <Vex/RHI/DX12/DX12Buffer.h>
#include <Vex/RHI/DX12/DX12DescriptorPool.h>
#include <Vex/RHI/DX12/DX12Formats.h>
#include <Vex/RHI/DX12/DX12GraphicsPipeline.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>
#include <Vex/RHI/DX12/DX12PipelineState.h>
#include <Vex/RHI/DX12/DX12ResourceLayout.h>
#include <Vex/RHI/DX12/DX12Texture.h>
#include <Vex/RHI/DX12/DX12TimestampQueryPool.h>

namespace vex::dx12
{

namespace CommandList_Internal
{

struct DX12BufferTextureCopyDesc
{
    D3D12_TEXTURE_COPY_LOCATION bufferLoc;
    D3D12_TEXTURE_COPY_LOCATION textureLoc;
    D3D12_BOX box;
};

static DX12BufferTextureCopyDesc GetCopyLocationsFromCopyDesc(RHIBuffer& buffer,
                                                              const RHITexture& texture,
                                                              const BufferTextureCopyDesc& desc)
{
    VEX_CHECK(ByteUtil::IsAligned<u64>(desc.bufferRegion.byteOffset, D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT),
              "Source offset should be aligned to 512 bytes!");

    D3D12_TEXTURE_COPY_LOCATION bufferLoc = {};
    bufferLoc.pResource = buffer.Impl().GetNativeBuffer();
    bufferLoc.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;

    TextureFormat format = texture.GetDesc().format;

    D3D12_RESOURCE_DESC textureDesc = texture.Impl().GetNativeTexture()->GetDesc();
    if (textureDesc.Flags & D3D12_RESOURCE_FLAG_USE_TIGHT_ALIGNMENT)
    {
        // Tight alignment means we have to force the alignment field to 0.
        textureDesc.Alignment = 0;
    }

    const u32 subresourceIndex = D3D12CalcSubresource(
        desc.textureRegion.subresource.startMip,
        texture.GetDesc().type == TextureType::Texture3D ? 0 : desc.textureRegion.subresource.startSlice,
        desc.textureRegion.subresource.GetStartPlane(),
        texture.GetDesc().mips,
        texture.GetDesc().GetSliceCount());

    auto [width, height, depth] =
        desc.textureRegion.GetExtents(texture.GetDesc(), desc.textureRegion.subresource.startMip);
    bufferLoc.SubresourceIndex = subresourceIndex;
    bufferLoc.PlacedFootprint.Offset = desc.bufferRegion.byteOffset;

    bufferLoc.PlacedFootprint.Footprint.Format = TextureFormatToDXGI(
        TextureUtil::GetCopyFormat(format, desc.textureRegion.subresource.GetSingleAspect(texture.GetDesc())),
        false);
    bufferLoc.PlacedFootprint.Footprint.Width = std::max(width, 1u);
    bufferLoc.PlacedFootprint.Footprint.Height = std::max(height, 1u);
    bufferLoc.PlacedFootprint.Footprint.Depth = std::max(depth, 1u);
    bufferLoc.PlacedFootprint.Footprint.RowPitch =
        ByteUtil::AlignUp<u64>(width * TextureUtil::GetPixelByteSizeFromFormat(format), TextureUtil::RowPitchAlignment);

    D3D12_TEXTURE_COPY_LOCATION textureLoc{};
    textureLoc.pResource = texture.Impl().GetNativeTexture();
    textureLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    textureLoc.SubresourceIndex = subresourceIndex;

    D3D12_BOX box = {};
    box.left = desc.textureRegion.offset.x;
    box.top = desc.textureRegion.offset.y;
    box.front = desc.textureRegion.offset.z;
    box.right = desc.textureRegion.offset.x + width;
    box.bottom = desc.textureRegion.offset.y + height;
    box.back = desc.textureRegion.offset.z + depth;

    return { .bufferLoc = bufferLoc, .textureLoc = textureLoc, .box = box };
}

} // namespace CommandList_Internal

DX12CommandList::DX12CommandList(NonNullPtr<DX12GPUContext> ctx, QueueType type)
    : RHICommandList{ type }
    , ctx{ ctx }
{
    D3D12_COMMAND_LIST_TYPE d3dType;
    switch (type)
    {
    case QueueType::Copy:
        d3dType = D3D12_COMMAND_LIST_TYPE_COPY;
        break;
    case QueueType::Compute:
        d3dType = D3D12_COMMAND_LIST_TYPE_COMPUTE;
        break;
    case QueueType::Graphics:
        d3dType = D3D12_COMMAND_LIST_TYPE_DIRECT;
        break;
    default:
        VEX_LOG(Fatal, "Invalid command queue type passed to command list creation.");
        std::unreachable();
    }

    // Create CommandList1 creates the command list closed by default.
    chk << ctx->device->CreateCommandList1(0, d3dType, D3D12_COMMAND_LIST_FLAG_NONE, IID_PPV_ARGS(&commandList));
    chk << ctx->device->CreateCommandAllocator(d3dType, IID_PPV_ARGS(&commandAllocator));
}

} // namespace vex::dx12

namespace vex
{

void RHICommandList::BeginRecording()
{
    auto& ctx = Impl().ctx;
    auto& commandList = Impl().commandList;
    auto& commandAllocator = Impl().commandAllocator;
    emitGPUScopedEvents = ctx->settings->runtime.emitGPUScopedEvents;
    chk << commandAllocator->Reset();
    chk << commandList->Reset(commandAllocator.Get(), nullptr);
    InvalidatePipelineState();
}

void RHICommandList::EndRecording()
{
    auto& commandList = Impl().commandList;
    chk << commandList->Close();
}

void RHICommandList::SetViewport(float x, float y, float width, float height, float minDepth, float maxDepth)
{
    auto& commandList = Impl().commandList;
    D3D12_VIEWPORT viewport[] = { {
        .TopLeftX = x,
        .TopLeftY = y,
        .Width = width,
        .Height = height,
        .MinDepth = minDepth,
        .MaxDepth = maxDepth,
    } };
    commandList->RSSetViewports(1, viewport);
}

void RHICommandList::SetScissor(i32 x, i32 y, u32 width, u32 height)
{
    auto& commandList = Impl().commandList;
    D3D12_RECT rect[] = { {
        .left = x,
        .top = y,
        .right = static_cast<LONG>(x + width),
        .bottom = static_cast<LONG>(y + height),
    } };
    commandList->RSSetScissorRects(1, rect);
}

void RHICommandList::SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState)
{
    auto& commandList = Impl().commandList;
    auto& boundPipelineState = Impl().boundPipelineState;
    ID3D12PipelineState* pipelineState = graphicsPipelineState.Impl().graphicsPSO.Get();
    if (pipelineState == boundPipelineState)
    {
        return;
    }
    commandList->SetPipelineState(pipelineState);
    boundPipelineState = pipelineState;
}

void RHICommandList::SetPipelineState(const RHIComputePipelineState& computePipelineState)
{
    auto& commandList = Impl().commandList;
    auto& boundPipelineState = Impl().boundPipelineState;
    ID3D12PipelineState* pipelineState = computePipelineState.Impl().computePSO.Get();
    if (pipelineState == boundPipelineState)
    {
        return;
    }
    commandList->SetPipelineState(pipelineState);
    boundPipelineState = pipelineState;
}

void RHICommandList::SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    auto& commandList = Impl().commandList;
    auto& boundPipelineState = Impl().boundPipelineState;
    ID3D12StateObject* stateObject = rayTracingPipelineState.Impl().stateObject.Get();
    if (stateObject == boundPipelineState)
    {
        return;
    }
    commandList->SetPipelineState1(stateObject);
    boundPipelineState = stateObject;
}

void RHICommandList::InvalidatePipelineState()
{
    auto& boundPipelineState = Impl().boundPipelineState;
    boundPipelineState = nullptr;
}

void RHICommandList::SetLayout(CommandListBindPoint bindPoint, RHIResourceLayout& layout)
{
    auto& commandList = Impl().commandList;
    VEX_CHECK(SupportsBindPoint(bindPoint),
              "Must use a valid bind point, command list of type {} does not support bind point {}.",
              type,
              bindPoint);

    // Set root signature.
    ID3D12RootSignature* globalRootSignature = layout.Impl().GetRootSignature().Get();
    switch (bindPoint)
    {
    case CommandListBindPoint::Graphics:
        commandList->SetGraphicsRootSignature(globalRootSignature);
        break;
    case CommandListBindPoint::Compute:
        commandList->SetComputeRootSignature(globalRootSignature);
        break;
    default:
        break;
    }
}

void RHICommandList::SetConstants(CommandListBindPoint bindPoint, Span<const byte> constants)
{
    auto& commandList = Impl().commandList;
    VEX_CHECK(SupportsBindPoint(bindPoint),
              "Must use a valid bind point, command list of type {} does not support bind point {}.",
              type,
              bindPoint);

    if (constants.empty())
    {
        return;
    }

    // Set local constants (in first slot of root signature).
    switch (bindPoint)
    {
    case CommandListBindPoint::Graphics:
        commandList->SetGraphicsRoot32BitConstants(
            0,
            static_cast<u32>(ByteUtil::DivRoundUp(constants.size(), sizeof(u32))),
            constants.data(),
            0);
        break;
    case CommandListBindPoint::Compute:
        commandList->SetComputeRoot32BitConstants(0,
                                                  static_cast<u32>(ByteUtil::DivRoundUp(constants.size(), sizeof(u32))),
                                                  constants.data(),
                                                  0);
        break;
    }
}

void RHICommandList::SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& layout)
{
    auto& commandList = Impl().commandList;
    const std::array heaps{
        descriptorPool.Impl().GetNativeDescriptorHeap().Get(),
        descriptorPool.Impl().GetNativeSamplerDescriptorHeap().Get(),
    };
    commandList->SetDescriptorHeaps(heaps.size(), heaps.data());
}

void RHICommandList::SetInputAssembly(InputAssembly inputAssembly)
{
    auto& commandList = Impl().commandList;
    commandList->IASetPrimitiveTopology(
        dx12::GraphicsPipeline::GetDX12PrimitiveTopologyFromInputAssembly(inputAssembly));
}

void RHICommandList::SetBlendConstants(std::array<float, 4> colorBlendConstants)
{
    auto& commandList = Impl().commandList;
    commandList->OMSetBlendFactor(colorBlendConstants.data());
}

void RHICommandList::SetStencilReference(u8 frontStencilReference, u8 backStencilReference)
{
    auto& ctx = Impl().ctx;
    auto& commandList = Impl().commandList;
    if (frontStencilReference == backStencilReference)
    {
        commandList->OMSetStencilRef(frontStencilReference);
        return;
    }

    VEX_CHECK(ctx->physicalDevice->SupportsIndependentFrontAndBackStencilRef(),
              "Your GPU does not support independent front and back stencil references, both references must be "
              "equal.");
    commandList->OMSetFrontAndBackStencilRef(frontStencilReference, backStencilReference);
}

void RHICommandList::SetDepthBounds(float minDepthBounds, float maxDepthBounds)
{
    auto& commandList = Impl().commandList;
    commandList->OMSetDepthBounds(minDepthBounds, maxDepthBounds);
}

RHITextureState RHICommandList::GetClearTextureBarrierState(const TextureDesc& desc,
                                                            [[maybe_unused]] Span<const TextureClearRect> clearRects)
{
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
    auto& commandList = Impl().commandList;

    const TextureDesc& desc = texture.GetDesc();
    const u16 startMip = subresource.startMip;
    const u16 endMip = startMip + subresource.GetMipCount(desc);
    auto MakeClearView = [&](u16 mip)
    {
        const bool is3D = desc.type == TextureType::Texture3D;
        return TextureViewDesc::Create(
            desc,
            TextureSubresource{
                .startMip = mip,
                .mipCount = 1,
                .startSlice = is3D ? 0u : subresource.startSlice,
                .sliceCount = is3D ? std::get<2>(TextureUtil::GetMipSize(desc, mip)) : subresource.GetSliceCount(desc),
            },
            usage);
    };

    std::vector<D3D12_RECT> dxClearRects;
    dxClearRects.reserve(clearRects.size());

    for (const TextureClearRect& clearRect : clearRects)
    {
        // Validation guarantees rects imply a single mip (startMip).
        dxClearRects.push_back({
            .left = clearRect.offsetX,
            .top = clearRect.offsetY,
            .right = static_cast<i32>(clearRect.offsetX + clearRect.GetExtentX(desc, startMip)),
            .bottom = static_cast<i32>(clearRect.offsetY + clearRect.GetExtentY(desc, startMip)),
        });
    }

    const Flags<TextureAspect> clearAspect = subresource.GetAspect(texture.GetDesc());

    // Clearing in DX12 allows for multiple slices to be cleared, however you cannot clear multiple mips with one
    // call.
    // Instead we iterate on the mips passed in by the user.
    if (usage == TextureUsage::RenderTarget)
    {
        for (u16 mip = startMip; mip < endMip; ++mip)
        {
            VEX_ASSERT(clearAspect & TextureAspect::Color,
                       "Clearing the color requires the TextureClear::ClearColor flag for texture: {}.",
                       texture.GetDesc().name);
            commandList->ClearRenderTargetView(texture.Impl().GetOrCreateRTVDSVView(MakeClearView(mip)),
                                               clearValue.color.data(),
                                               dxClearRects.size(),
                                               !dxClearRects.empty() ? dxClearRects.data() : nullptr);
        }
    }
    else if (usage == TextureUsage::DepthStencil)
    {
        for (u16 mip = startMip; mip < endMip; ++mip)
        {
            D3D12_CLEAR_FLAGS clearFlags = static_cast<D3D12_CLEAR_FLAGS>(0);
            if (clearAspect & TextureAspect::Depth)
            {
                clearFlags |= D3D12_CLEAR_FLAG_DEPTH;
            }
            if (clearAspect & TextureAspect::Stencil)
            {
                clearFlags |= D3D12_CLEAR_FLAG_STENCIL;
            }
            VEX_ASSERT(std::to_underlying(clearFlags) != 0,
                       "Clear flags for the depth-stencil cannot be 0, you must either clear depth, stencil, or both "
                       "for texture: {}!",
                       texture.GetDesc().name);

            commandList->ClearDepthStencilView(texture.Impl().GetOrCreateRTVDSVView(MakeClearView(mip)),
                                               clearFlags,
                                               clearValue.depth,
                                               clearValue.stencil,
                                               dxClearRects.size(),
                                               !dxClearRects.empty() ? dxClearRects.data() : nullptr);
        }
    }
    else
    {
        VEX_LOG(Fatal,
                "The usage of the passed binding \"{}\" doesn't support clearing. Make sure you specify "
                "the correct usage.",
                texture.GetDesc().name);
    }
}

void RHICommandList::EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                                  Span<const RHITextureBarrier> textureBarriers,
                                  Span<const GlobalBarrier> globalBarriers)
{
    auto& commandList = Impl().commandList;
    auto& scratchBufferBarriers = Impl().scratchBufferBarriers;
    auto& scratchTextureBarriers = Impl().scratchTextureBarriers;
    auto& scratchBarrierGroups = Impl().scratchBarrierGroups;
    scratchBufferBarriers.clear();
    scratchBufferBarriers.reserve(bufferBarriers.size());
    for (const auto& bb : bufferBarriers)
    {
        const bool bufferAllowsUnorderedAccess =
            bb.buffer->GetDesc().usage &
            (BufferUsage::ShaderReadWrite | BufferUsage::AccelerationStructure | BufferUsage::Scratch);

        D3D12_BUFFER_BARRIER dx12Barrier = {};
        dx12Barrier.SyncBefore = dx12::BarrierSyncToDX12(bb.barrier.srcSync);
        dx12Barrier.SyncAfter = dx12::BarrierSyncToDX12(bb.barrier.dstSync);
        dx12Barrier.AccessBefore =
            dx12::BarrierAccessToDX12(bb.barrier.srcAccess, type, false, bufferAllowsUnorderedAccess);
        dx12Barrier.AccessAfter =
            dx12::BarrierAccessToDX12(bb.barrier.dstAccess, type, false, bufferAllowsUnorderedAccess);
        dx12Barrier.pResource = bb.buffer->Impl().GetNativeBuffer();
        // Buffer range - for now, barrier entire buffer.
        dx12Barrier.Offset = 0;
        dx12Barrier.Size = std::numeric_limits<u64>::max();
        scratchBufferBarriers.push_back(std::move(dx12Barrier));
    }

    scratchTextureBarriers.clear();
    scratchTextureBarriers.reserve(textureBarriers.size());
    for (const auto& tb : textureBarriers)
    {
        const bool textureAllowsUnorderedAccess = tb.texture->GetDesc().usage & TextureUsage::ShaderReadWrite;

        // Check if we can use the fast-path.
        D3D12_TEXTURE_BARRIER dx12Barrier = {};
        dx12Barrier.SyncBefore = dx12::BarrierSyncToDX12(tb.barrier.srcSync);
        dx12Barrier.SyncAfter = dx12::BarrierSyncToDX12(tb.barrier.dstSync);
        dx12Barrier.AccessBefore =
            dx12::BarrierAccessToDX12(tb.barrier.srcAccess, type, true, textureAllowsUnorderedAccess);
        dx12Barrier.AccessAfter =
            dx12::BarrierAccessToDX12(tb.barrier.dstAccess, type, true, textureAllowsUnorderedAccess);
        dx12Barrier.LayoutBefore = dx12::TextureLayoutToDX12(tb.srcLayout);
        dx12Barrier.LayoutAfter = dx12::TextureLayoutToDX12(tb.dstLayout);
        dx12Barrier.pResource = tb.texture->Impl().GetNativeTexture();

        // Copy queues only support UNDEFINED and COMMON layouts.
        if (type == QueueType::Copy)
        {
            static constexpr auto SanitizeForCopy = [](D3D12_BARRIER_LAYOUT& layout)
            {
                if (layout != D3D12_BARRIER_LAYOUT_UNDEFINED && layout != D3D12_BARRIER_LAYOUT_COMMON)
                {
                    layout = D3D12_BARRIER_LAYOUT_COMMON;
                }
            };

            SanitizeForCopy(dx12Barrier.LayoutBefore);
            SanitizeForCopy(dx12Barrier.LayoutAfter);
        }

        // DX12 requirements for NO_ACCESS.
        if (dx12Barrier.AccessBefore == D3D12_BARRIER_ACCESS_NO_ACCESS)
        {
            dx12Barrier.SyncBefore = D3D12_BARRIER_SYNC_NONE;
        }
        if (dx12Barrier.AccessAfter == D3D12_BARRIER_ACCESS_NO_ACCESS)
        {
            dx12Barrier.SyncAfter = D3D12_BARRIER_SYNC_NONE;
        }

        const auto& desc = tb.texture->GetDesc();

        // Handle binding subresource, to allow for a transition per-mip / per-slice.
        dx12Barrier.Subresources.IndexOrFirstMipLevel = tb.subresource.startMip;
        dx12Barrier.Subresources.NumMipLevels = tb.subresource.GetMipCount(desc);
        dx12Barrier.Subresources.FirstArraySlice = tb.subresource.startSlice;
        dx12Barrier.Subresources.NumArraySlices = tb.subresource.GetSliceCount(desc);
        dx12Barrier.Subresources.FirstPlane = tb.subresource.GetStartPlane();
        dx12Barrier.Subresources.NumPlanes = tb.subresource.GetPlaneCount(desc);
        dx12Barrier.Flags = D3D12_TEXTURE_BARRIER_FLAG_NONE;
        scratchTextureBarriers.push_back(std::move(dx12Barrier));
    }

    D3D12_GLOBAL_BARRIER dx12GlobalBarrier{
        .SyncBefore = D3D12_BARRIER_SYNC_NONE,
        .SyncAfter = D3D12_BARRIER_SYNC_NONE,
        .AccessBefore = D3D12_BARRIER_ACCESS_COMMON,
        .AccessAfter = D3D12_BARRIER_ACCESS_COMMON,
    };

    bool allowsAnyAccessAfter = false;
    for (const auto& gb : globalBarriers)
    {
        const D3D12_BARRIER_ACCESS accessAfter = dx12::BarrierAccessToDX12(gb.dstAccess, type, false, true);
        dx12GlobalBarrier.SyncBefore |= dx12::BarrierSyncToDX12(gb.srcSync);
        dx12GlobalBarrier.SyncAfter |= dx12::BarrierSyncToDX12(gb.dstSync);
        dx12GlobalBarrier.AccessBefore |= dx12::BarrierAccessToDX12(gb.srcAccess, type, false, true);
        dx12GlobalBarrier.AccessAfter |= accessAfter;
        allowsAnyAccessAfter |= accessAfter == D3D12_BARRIER_ACCESS_COMMON;
    }

    // D3D12_BARRIER_ACCESS_COMMON is 0, so merging it with other accesses loses it.
    if (allowsAnyAccessAfter)
    {
        static constexpr D3D12_BARRIER_ACCESS AccelerationStructureAccess =
            D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_READ |
            D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_WRITE;
        if (!!(dx12GlobalBarrier.AccessAfter & AccelerationStructureAccess))
        {
            // The common access does not include acceleration structures, so the shader reads have to be explicit.
            dx12GlobalBarrier.AccessAfter |= D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
        }
        else
        {
            dx12GlobalBarrier.AccessAfter = D3D12_BARRIER_ACCESS_COMMON;
        }
    }

    // DX12 limitation with global barriers.
    if (!dx12GlobalBarrier.AccessBefore)
    {
        dx12GlobalBarrier.AccessAfter = D3D12_BARRIER_ACCESS_COMMON;
    }

    // Take our barriers and now insert them into groups to be sent to the command list.
    scratchBarrierGroups.clear();
    scratchBarrierGroups.reserve(!scratchTextureBarriers.empty() + !scratchBufferBarriers.empty() + 1);

    if (!scratchTextureBarriers.empty())
    {
        scratchBarrierGroups.push_back(
            CD3DX12_BARRIER_GROUP{ static_cast<UINT>(scratchTextureBarriers.size()), scratchTextureBarriers.data() });
    }

    if (!scratchBufferBarriers.empty())
    {
        scratchBarrierGroups.push_back(
            CD3DX12_BARRIER_GROUP{ static_cast<UINT>(scratchBufferBarriers.size()), scratchBufferBarriers.data() });
    }

    if (!!dx12GlobalBarrier.SyncBefore || !!dx12GlobalBarrier.SyncAfter || !!dx12GlobalBarrier.AccessBefore ||
        !!dx12GlobalBarrier.AccessAfter)
    {
        scratchBarrierGroups.push_back(CD3DX12_BARRIER_GROUP{ 1, &dx12GlobalBarrier });
    }

    VEX_ASSERT(!scratchBarrierGroups.empty(), "BarrierGroups cannot be empty...");
    commandList->Barrier(scratchBarrierGroups.size(), scratchBarrierGroups.data());
}

void RHICommandList::BeginRendering(const RHIDrawResources& resources)
{
    auto& commandList = Impl().commandList;
    InlineVector<CD3DX12_CPU_DESCRIPTOR_HANDLE, GMaxSimultaneousRenderTargetCount> rtvHandles;

    std::optional<CD3DX12_CPU_DESCRIPTOR_HANDLE> dsvHandle;

    for (const auto& [texture, view] : resources.renderTargets)
    {
        rtvHandles.emplace_back(texture->Impl().GetOrCreateRTVDSVView(view));
    }

    if (resources.depthStencil)
    {
        dsvHandle = resources.depthStencil->texture->Impl().GetOrCreateRTVDSVView(resources.depthStencil->view);
    }

    // Bind RTV and DSVs
    if (type == QueueType::Graphics)
    {
        CD3DX12_CPU_DESCRIPTOR_HANDLE* dsvHandlePtr = dsvHandle.has_value() ? &dsvHandle.value() : nullptr;
        commandList->OMSetRenderTargets(static_cast<u32>(rtvHandles.size()), rtvHandles.data(), false, dsvHandlePtr);
    }
    else
    {
        VEX_ASSERT(!dsvHandle.has_value() && rtvHandles.empty(),
                   "Cannot bind a depth stencil or render target to a non-graphics queue CommandList.");
    }
}

void RHICommandList::EndRendering()
{
    // Nothing to do here
}

void RHICommandList::Draw(u32 vertexCount, u32 instanceCount, u32 vertexOffset, u32 instanceOffset)
{
    auto& commandList = Impl().commandList;
    if (type != QueueType::Graphics)
    {
        VEX_LOG(Fatal, "Cannot use draw calls with a non-graphics command queue.");
    }

    commandList->DrawInstanced(vertexCount, instanceCount, vertexOffset, instanceOffset);
}

void RHICommandList::DrawIndexed(
    u32 indexCount, u32 instanceCount, u32 indexOffset, i32 vertexOffset, u32 instanceOffset)
{
    auto& commandList = Impl().commandList;
    if (type != QueueType::Graphics)
    {
        VEX_LOG(Fatal, "Cannot use draw calls with a non-graphics command queue.");
    }

    commandList->DrawIndexedInstanced(indexCount, instanceCount, indexOffset, vertexOffset, instanceOffset);
}

void RHICommandList::SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers)
{
    auto& commandList = Impl().commandList;
    if (type != QueueType::Graphics)
    {
        VEX_LOG(Fatal, "Cannot use draw calls with a non-graphics command queue.");
    }

    std::vector<D3D12_VERTEX_BUFFER_VIEW> views;
    views.reserve(vertexBuffers.size());
    for (auto& [buffer, view] : vertexBuffers)
    {
        views.push_back(buffer->Impl().GetVertexBufferView(view));
    }
    commandList->IASetVertexBuffers(startSlot, views.size(), views.data());
}

void RHICommandList::SetIndexBuffer(const RHIIndexBufferView& indexBuffer)
{
    auto& commandList = Impl().commandList;
    if (type != QueueType::Graphics)
    {
        VEX_LOG(Fatal, "Cannot use draw calls with a non-graphics command queue.");
    }

    D3D12_INDEX_BUFFER_VIEW indexBufferView = indexBuffer.buffer->Impl().GetIndexBufferView(indexBuffer.view);
    commandList->IASetIndexBuffer(&indexBufferView);
}

void RHICommandList::Dispatch(const std::array<u32, 3>& groupCount)
{
    auto& commandList = Impl().commandList;
    switch (type)
    {
    case QueueType::Graphics:
    case QueueType::Compute:
        commandList->Dispatch(groupCount[0], groupCount[1], groupCount[2]);
        break;
    case QueueType::Copy:
    default:
        VEX_LOG(Fatal, "Cannot use dispatch with a non-compute capable command queue.");
        break;
    }
}

void RHICommandList::DispatchMesh(const std::array<u32, 3>& groupCount)
{
    auto& commandList = Impl().commandList;
    switch (type)
    {
    case QueueType::Graphics:
        commandList->DispatchMesh(groupCount[0], groupCount[1], groupCount[2]);
        break;
    case QueueType::Compute:
    case QueueType::Copy:
    default:
        VEX_LOG(Fatal, "Cannot use mesh shading with a non-graphics capable command queue.");
        break;
    }
}

void RHICommandList::TraceRays(const TraceRaysDesc& rayTracingArgs,
                               const RHIRayTracingPipelineState& rayTracingPipelineState)
{
    auto& commandList = Impl().commandList;
    // Attach shader record and tables.
    D3D12_DISPATCH_RAYS_DESC rayDesc{
        .Width = rayTracingArgs.width,
        .Height = rayTracingArgs.height,
        .Depth = rayTracingArgs.depth,
    };

    rayTracingPipelineState.Impl().PrepareDispatchRays(rayDesc, rayTracingArgs);

    switch (type)
    {
    case QueueType::Graphics:
    case QueueType::Compute:
        commandList->DispatchRays(&rayDesc);
    case QueueType::Copy:
    default:
        break;
    }
}

void RHICommandList::GenerateMips(RHITexture& texture, const TextureSubresource& subresource)
{
    VEX_CHECK(false, "DX12 does not support built-in mip generation.");
}

void RHICommandList::Copy(RHITexture& src, RHITexture& dst)
{
    auto& commandList = Impl().commandList;
    VEX_ASSERT(src.GetDesc().width == dst.GetDesc().width && src.GetDesc().height == dst.GetDesc().height &&
                   src.GetDesc().depthOrSliceCount == dst.GetDesc().depthOrSliceCount &&
                   src.GetDesc().mips == dst.GetDesc().mips && src.GetDesc().format == dst.GetDesc().format,
               "The two textures must be compatible in order to Copy to be useable.");
    commandList->CopyResource(dst.Impl().GetNativeTexture(), src.Impl().GetNativeTexture());
}

void RHICommandList::Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescs)
{
    auto& commandList = Impl().commandList;
    ID3D12Resource* srcTexture = src.Impl().GetNativeTexture();
    ID3D12Resource* dstTexture = dst.Impl().GetNativeTexture();

    for (const auto& [srcRegion, dstRegion] : textureCopyDescs)
    {
        for (u16 mip = 0; mip < srcRegion.subresource.GetMipCount(src.GetDesc()); ++mip)
        {
            const u16 srcMip = srcRegion.subresource.startMip + mip;
            const u16 dstMip = dstRegion.subresource.startMip + mip;

            D3D12_BOX srcBox = {};
            srcBox.left = srcRegion.offset.x;
            srcBox.top = srcRegion.offset.y;
            srcBox.front = srcRegion.offset.z;
            srcBox.right = srcRegion.offset.x + srcRegion.extent.GetWidth(src.GetDesc(), srcMip);
            srcBox.bottom = srcRegion.offset.y + srcRegion.extent.GetHeight(src.GetDesc(), srcMip);
            srcBox.back = srcRegion.offset.z + srcRegion.extent.GetDepth(src.GetDesc(), srcMip);

            for (u32 slice = 0; slice < srcRegion.subresource.GetSliceCount(src.GetDesc()); ++slice)
            {
                D3D12_TEXTURE_COPY_LOCATION srcLoc = {};
                srcLoc.pResource = srcTexture;
                srcLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                srcLoc.SubresourceIndex = (srcRegion.subresource.startSlice + slice) * src.GetDesc().mips + srcMip;

                D3D12_TEXTURE_COPY_LOCATION dstLoc = {};
                dstLoc.pResource = dstTexture;
                dstLoc.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                dstLoc.SubresourceIndex = (dstRegion.subresource.startSlice + slice) * dst.GetDesc().mips + dstMip;

                commandList->CopyTextureRegion(&dstLoc,
                                               dstRegion.offset.x,
                                               dstRegion.offset.y,
                                               dstRegion.offset.z,
                                               &srcLoc,
                                               &srcBox);
            }
        }
    }
}

void RHICommandList::Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription)
{
    auto& commandList = Impl().commandList;
    commandList->CopyBufferRegion(dst.Impl().GetNativeBuffer(),
                                  bufferCopyDescription.dstOffset,
                                  src.Impl().GetNativeBuffer(),
                                  bufferCopyDescription.srcOffset,
                                  bufferCopyDescription.GetByteSize(src.GetDesc()));
}

void RHICommandList::Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto& commandList = Impl().commandList;
    using namespace dx12::CommandList_Internal;
    for (const BufferTextureCopyDesc& copyDesc : copyDescriptions)
    {
        DX12BufferTextureCopyDesc locations = GetCopyLocationsFromCopyDesc(src, dst, copyDesc);
        commandList->CopyTextureRegion(&locations.textureLoc,
                                       copyDesc.textureRegion.offset.x,
                                       copyDesc.textureRegion.offset.y,
                                       copyDesc.textureRegion.offset.z,
                                       &locations.bufferLoc,
                                       &locations.box);
    }
}

void RHICommandList::Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescriptions)
{
    auto& commandList = Impl().commandList;
    for (const BufferTextureCopyDesc& copyDesc : copyDescriptions)
    {
        auto locations = dx12::CommandList_Internal::GetCopyLocationsFromCopyDesc(dst, src, copyDesc);
        commandList->CopyTextureRegion(&locations.bufferLoc, 0, 0, 0, &locations.textureLoc, &locations.box);
    }
}

QueryHandle RHICommandList::BeginTimestampQuery()
{
    auto& commandList = Impl().commandList;
    QueryHandle handle = queryPool->AllocateQuery(GetQueue());
    commandList->EndQuery(queryPool->Impl().GetNativeQueryHeap(), D3D12_QUERY_TYPE_TIMESTAMP, handle.GetIndex() * 2);
    queries.push_back(handle);
    return handle;
}

void RHICommandList::EndTimestampQuery(QueryHandle handle)
{
    auto& commandList = Impl().commandList;
    commandList->EndQuery(queryPool->Impl().GetNativeQueryHeap(),
                          D3D12_QUERY_TYPE_TIMESTAMP,
                          handle.GetIndex() * 2 + 1);
}

void RHICommandList::ResolveTimestampQueries(u32 firstQuery, u32 queryCount)
{
    auto& commandList = Impl().commandList;
    commandList->ResolveQueryData(queryPool->Impl().GetNativeQueryHeap(),
                                  D3D12_QUERY_TYPE_TIMESTAMP,
                                  firstQuery,
                                  queryCount,
                                  queryPool->GetTimestampBuffer().Impl().GetNativeBuffer(),
                                  firstQuery * sizeof(u64));
}

void RHICommandList::BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer)
{
    auto& commandList = Impl().commandList;
    VEX_ASSERT(as.GetDesc().type == ASType::BottomLevel, "Invalid Acceleration Structure type...");
    // Build the BLAS.
    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc{};
    buildDesc.Inputs = D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS{
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL,
        .Flags = dx12::ASBuildFlagsToDX12ASBuildFlags(as.GetDesc().buildFlags),
        .NumDescs = static_cast<u32>(as.Impl().GetGeometryDescs().size()),
        .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY,
        .pGeometryDescs = as.Impl().GetGeometryDescs().data(),
        // TODO(https://trello.com/c/YPn5ypzR): handle opacity micromaps
    };
    buildDesc.ScratchAccelerationStructureData = scratchBuffer.Impl().GetGPUVirtualAddress();
    buildDesc.DestAccelerationStructureData = as.GetRHIBuffer().Impl().GetGPUVirtualAddress();
    // TODO(https://trello.com/c/LIEtASpP): handle BLAS update.
    buildDesc.SourceAccelerationStructureData = NULL;
    commandList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
}

void RHICommandList::BuildTLAS(RHIAccelerationStructure& as,
                               RHIBuffer& scratchBuffer,
                               RHIBuffer& uploadBuffer,
                               const RHITLASBuildDesc& desc)
{
    auto& commandList = Impl().commandList;
    VEX_ASSERT(as.GetDesc().type == ASType::TopLevel, "Invalid Acceleration Structure type...");

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_DESC buildDesc = {};
    buildDesc.Inputs = D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS{
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL,
        .Flags = dx12::ASBuildFlagsToDX12ASBuildFlags(as.GetDesc().buildFlags),
        .NumDescs = static_cast<u32>(desc.instances.size()),
        .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY,
        .InstanceDescs = uploadBuffer.Impl().GetGPUVirtualAddress(),
    };
    buildDesc.ScratchAccelerationStructureData = scratchBuffer.Impl().GetGPUVirtualAddress();
    buildDesc.DestAccelerationStructureData = as.GetRHIBuffer().Impl().GetGPUVirtualAddress();
    // TODO(https://trello.com/c/LIEtASpP): handle TLAS update.
    buildDesc.SourceAccelerationStructureData = NULL;
    commandList->BuildRaytracingAccelerationStructure(&buildDesc, 0, nullptr);
}

void RHICommandList::EmitBeginEvent(const char* label, std::array<float, 3> color)
{
    PIXBeginEvent(Impl().commandList.Get(),
                  PIX_COLOR(static_cast<BYTE>(color[0] * 255.0f),
                            static_cast<BYTE>(color[1] * 255.0f),
                            static_cast<BYTE>(color[2] * 255.0f)),
                  label);
}

void RHICommandList::EmitEndEvent()
{
    PIXEndEvent(Impl().commandList.Get());
}

} // namespace vex
