#include "ResourceBindingUtils.h"

#include <utility>

#include <Vex/Framework/Graphics.h>

#include <Vex/RHI/RHIBindings.h>

namespace vex
{

RHIBufferRange ResourceBindingUtils::GetBufferRange(Graphics& graphics, const BufferBinding& bufferBinding)
{
    return {
        .buffer = graphics.GetRHIBuffer(bufferBinding.buffer.handle),
        .byteOffset = bufferBinding.region.byteOffset,
        .byteSize = bufferBinding.region.GetByteSize(bufferBinding.buffer.GetDesc()),
        .strideByteSize = bufferBinding.strideByteSize,
    };
}

RHIBufferRange ResourceBindingUtils::GetBufferRange(Graphics& graphics, const IndexBufferBinding& indexBufferBinding)
{
    return {
        .buffer = graphics.GetRHIBuffer(indexBufferBinding.buffer.handle),
        .byteOffset = indexBufferBinding.region.byteOffset,
        .byteSize = indexBufferBinding.region.GetByteSize(indexBufferBinding.buffer.GetDesc()),
        .strideByteSize = std::to_underlying(indexBufferBinding.format) / 8u,
    };
}

RHIDrawResources ResourceBindingUtils::CollectRHIDrawResources(Graphics& graphics,
                                                               Span<const RenderTargetBinding> renderTargets,
                                                               const DepthStencilBinding* depthStencil)
{
    RHIDrawResources drawResources;
    for (const RenderTargetBinding& rt : renderTargets)
    {
        const TextureSubresource subresource{
            .startMip = rt.mip,
            .mipCount = 1,
            .startSlice = rt.startDepthSlice,
            .sliceCount = rt.depthSliceCount,
            .aspect = TextureAspect::Color,
        };
        drawResources.renderTargets.push_back(RHIRenderTarget{
            .view = graphics.GetRHIView(
                rt.texture.handle,
                TextureViewDesc::Create(rt.texture.GetDesc(), subresource, TextureUsage::RenderTarget, rt.isSRGB)),
            .loadOp = rt.loadOp,
            .storeOp = rt.storeOp,
            .clearValue = rt.clearValue.value_or(rt.texture.GetDesc().clearValue),
        });
    }
    if (depthStencil)
    {
        const TextureSubresource subresource{
            .startMip = depthStencil->mip,
            .mipCount = 1,
            .startSlice = depthStencil->startDepthSlice,
            .sliceCount = depthStencil->depthSliceCount,
            .aspect = depthStencil->aspect,
        };
        drawResources.depthStencil = RHIDepthStencil{
            .view = graphics.GetRHIView(
                depthStencil->texture.handle,
                TextureViewDesc::Create(depthStencil->texture.GetDesc(), subresource, TextureUsage::DepthStencil)),
            .depthLoadOp = depthStencil->depthLoadOp,
            .depthStoreOp = depthStencil->depthStoreOp,
            .stencilLoadOp = depthStencil->stencilLoadOp,
            .stencilStoreOp = depthStencil->stencilStoreOp,
            .clearValue = depthStencil->clearValue.value_or(depthStencil->texture.GetDesc().clearValue),
        };
    }
    return drawResources;
}

} // namespace vex
