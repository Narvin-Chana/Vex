#pragma once

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/ViewDesc.h>
#include <Vex/Framework/Bindings.h>
#include <Vex/Framework/RenderingDesc.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

class Graphics;

struct ResourceBindingUtils
{

    static RHIBufferRange GetBufferRange(Graphics& graphics, const VertexBufferBinding& vertexBufferBinding);
    static RHIBufferRange GetBufferRange(Graphics& graphics, const IndexBufferBinding& indexBufferBinding);

    // Collects draw resources from a set of render targets and an optional depth stencil.
    static RHIDrawResources CollectRHIDrawResources(Graphics& graphics,
                                                    Span<const RenderTargetBinding> renderTargets,
                                                    const DepthStencilBinding* depthStencil);
};

} // namespace vex
