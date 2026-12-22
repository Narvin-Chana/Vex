#include "ResourceBindingUtils.h"

#include <utility>

#include <Vex/Framework/Graphics.h>

#include <Vex/RHI/RHIBindings.h>

namespace vex
{

TextureViewDesc ResourceBindingUtils::GetViewDesc(const TextureBinding& textureBinding)
{
    return TextureViewDesc::Create(textureBinding.texture.GetDesc(),
                                   textureBinding.subresource,
                                   static_cast<TextureUsage>(textureBinding.usage),
                                   textureBinding.isSRGB,
                                   textureBinding.viewTypeOverride);
}

BufferViewDesc ResourceBindingUtils::GetViewDesc(const BufferBinding& bufferBinding)
{
    const BufferDesc& bufferDesc = bufferBinding.buffer.GetDesc();
    return {
        .usage = bufferBinding.usage,
        .region = {
            .byteOffset = bufferBinding.region.byteOffset,
            .byteSize = bufferBinding.region.GetByteSize(bufferDesc),
        },
        .strideByteSize = bufferBinding.strideByteSize,
        .isAccelerationStructure = bufferDesc.usage.IsSet(BufferUsage::AccelerationStructure),
    };
}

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
        drawResources.renderTargets.push_back(graphics.GetRHIView(
            rt.texture.handle,
            TextureViewDesc::Create(rt.texture.GetDesc(), subresource, TextureUsage::RenderTarget, rt.isSRGB)));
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
        drawResources.depthStencil = &graphics.GetRHIView(
            depthStencil->texture.handle,
            TextureViewDesc::Create(depthStencil->texture.GetDesc(), subresource, TextureUsage::DepthStencil));
    }
    return drawResources;
}

} // namespace vex
