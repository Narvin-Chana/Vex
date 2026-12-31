#include "ResourceBindingUtils.h"

#include <utility>

#include <Vex/Framework/Graphics.h>

#include <Vex/RHI/RHIBindings.h>

namespace vex
{

RHIBufferRange ResourceBindingUtils::GetBufferRange(Graphics& graphics, const VertexBufferBinding& vertexBufferBinding)
{
    return {
        .buffer = graphics.GetRHIBuffer(vertexBufferBinding.buffer.handle),
        .byteOffset = vertexBufferBinding.region.byteOffset,
        .byteSize = vertexBufferBinding.region.GetByteSize(vertexBufferBinding.buffer.GetDesc()),
        .strideByteSize = vertexBufferBinding.strideByteSize,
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
        const TextureDesc& desc = depthStencil->texture.GetDesc();
        TextureViewDesc viewDesc = TextureViewDesc::Create(desc, subresource, TextureUsage::DepthStencil);
        // Aspects which are not bound must be left untouched.
        const Flags<TextureAspect> boundAspect = subresource.GetAspect(desc);
        const bool isDepthBound = boundAspect & TextureAspect::Depth;
        const bool isStencilBound = boundAspect & TextureAspect::Stencil;
        viewDesc.readOnlyDepth = depthStencil->readOnlyDepth || !isDepthBound;
        viewDesc.readOnlyStencil =
            FormatUtil::IsDepthAndStencilFormat(desc.format) && (depthStencil->readOnlyStencil || !isStencilBound);
        drawResources.depthStencil = RHIDepthStencil{
            .view = graphics.GetRHIView(depthStencil->texture.handle, viewDesc),
            .depthLoadOp = isDepthBound ? depthStencil->depthLoadOp : LoadOp::Load,
            .depthStoreOp = isDepthBound ? depthStencil->depthStoreOp : StoreOp::Store,
            .stencilLoadOp = isStencilBound ? depthStencil->stencilLoadOp : LoadOp::Load,
            .stencilStoreOp = isStencilBound ? depthStencil->stencilStoreOp : StoreOp::Store,
            .clearValue = depthStencil->clearValue.value_or(desc.clearValue),
        };
    }
    return drawResources;
}

} // namespace vex
