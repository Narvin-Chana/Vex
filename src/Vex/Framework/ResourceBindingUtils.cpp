#include "ResourceBindingUtils.h"

#include <Vex/Core/Utility/Visitor.h>
#include <Vex/Framework/Graphics.h>

#include <Vex/RHI/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHITexture.h>

namespace vex
{

RHITextureView ResourceBindingUtils::GetRHITextureView(Graphics& graphics, const TextureBinding& textureBinding)
{
    RHITexture& texture = graphics.GetRHITexture(textureBinding.texture.handle);
    return RHITextureView{
        .texture = texture,
        .view = TextureViewDesc::Create(texture.GetDesc(),
                                        textureBinding.subresource,
                                        static_cast<TextureUsage>(textureBinding.usage),
                                        textureBinding.isSRGB,
                                        textureBinding.viewTypeOverride),
    };
}

RHIBufferView ResourceBindingUtils::GetRHIBufferView(Graphics& graphics, const BufferBinding& bufferBinding)
{
    RHIBuffer& buffer = graphics.GetRHIBuffer(bufferBinding.buffer.handle);
    return RHIBufferView{
        .buffer = buffer,
        .view =
            BufferViewDesc{
                .usage = bufferBinding.usage,
                .region =
                    BufferRegion{
                        .byteOffset = bufferBinding.region.byteOffset,
                        .byteSize = bufferBinding.region.GetByteSize(buffer.GetDesc()),
                    },
                .strideByteSize = bufferBinding.strideByteSize,
                .isAccelerationStructure = buffer.GetDesc().usage.IsSet(BufferUsage::AccelerationStructure),
            },
    };
}

RHIBufferView ResourceBindingUtils::GetRHIBufferView(Graphics& graphics,
                                                     const AccelerationStructure& accelerationStructure)
{
    RHIAccelerationStructure& as = graphics.GetRHIAccelerationStructure(accelerationStructure.handle);
    RHIBuffer& buffer = as.GetRHIBuffer();
    return RHIBufferView{
        .buffer = buffer,
        .view =
            BufferViewDesc{
                .usage = BufferBindingUsage::Invalid,
                .region =
                    BufferRegion{
                        .byteOffset = 0,
                        .byteSize = buffer.GetDesc().byteSize,
                    },
                .strideByteSize = 0,
                .isAccelerationStructure = true,
            },
    };
}

RHIIndexBufferView ResourceBindingUtils::GetRHIIndexBufferView(Graphics& graphics,
                                                               const IndexBufferBinding& indexBufferBinding)
{
    RHIBuffer& buffer = graphics.GetRHIBuffer(indexBufferBinding.buffer.handle);
    return RHIIndexBufferView{
        .buffer = buffer,
        .view =
            IndexBufferViewDesc{
                .region =
                    BufferRegion{
                        .byteOffset = indexBufferBinding.region.byteOffset,
                        .byteSize = indexBufferBinding.region.GetByteSize(buffer.GetDesc()),
                    },
                .format = indexBufferBinding.format,
            },
    };
}

RHIDrawResources ResourceBindingUtils::CollectRHIDrawResources(Graphics& graphics,
                                                               Span<const RenderTargetBinding> renderTargets,
                                                               const DepthStencilBinding* depthStencil)
{
    RHIDrawResources drawResources;
    for (const auto& rt : renderTargets)
    {
        RHITexture& rhiTexture = graphics.GetRHITexture(rt.texture.handle);
        const TextureViewDesc viewDesc = TextureViewDesc::Create(rhiTexture.GetDesc(),
                                                                 TextureSubresource{
                                                                     .startMip = rt.mip,
                                                                     .mipCount = 1,
                                                                     .startSlice = rt.startDepthSlice,
                                                                     .sliceCount = rt.depthSliceCount,
                                                                     .aspect = TextureAspect::Color,
                                                                 },
                                                                 TextureUsage::RenderTarget,
                                                                 rt.isSRGB);
        drawResources.renderTargets.push_back(RHIRenderTargetView{
            .texture = rhiTexture,
            .view = viewDesc,
            .rhiView = graphics.GetRHIView(rt.texture.handle, viewDesc),
        });
    }
    if (depthStencil)
    {
        RHITexture& texture = graphics.GetRHITexture(depthStencil->texture.handle);
        const TextureViewDesc viewDesc = TextureViewDesc::Create(texture.GetDesc(),
                                                                 TextureSubresource{
                                                                     .startMip = depthStencil->mip,
                                                                     .mipCount = 1,
                                                                     .startSlice = depthStencil->startDepthSlice,
                                                                     .sliceCount = depthStencil->depthSliceCount,
                                                                     .aspect = depthStencil->aspect,
                                                                 },
                                                                 TextureUsage::DepthStencil);
        drawResources.depthStencil = RHIDepthStencilView{
            .texture = texture,
            .view = viewDesc,
            .rhiView = graphics.GetRHIView(depthStencil->texture.handle, viewDesc),
        };
    }
    return drawResources;
}

} // namespace vex