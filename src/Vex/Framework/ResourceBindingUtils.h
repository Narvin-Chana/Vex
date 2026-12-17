#pragma once

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Framework/Bindings.h>

#include <Vex/RHI/RHIBindings.h>

namespace vex
{

class Graphics;

struct ResourceBindingUtils
{
    static RHITextureView GetRHITextureView(Graphics& graphics, const TextureBinding& textureBinding);
    static RHIBufferView GetRHIBufferView(Graphics& graphics, const BufferBinding& bufferBinding);
    static RHIBufferView GetRHIBufferView(Graphics& graphics, const AccelerationStructure& accelerationStructure);
    static RHIIndexBufferView GetRHIIndexBufferView(Graphics& graphics, const IndexBufferBinding& indexBufferBinding);

    // Collects draw resources from a set of render targets and an optional depth stencil.
    static RHIDrawResources CollectRHIDrawResources(Graphics& graphics,
                                                    Span<const RenderTargetBinding> renderTargets,
                                                    const DepthStencilBinding* depthStencil);
};

} // namespace vex
