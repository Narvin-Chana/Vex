#pragma once

#include <optional>

#include <Vex/Core/Containers/InlineVector.h>
#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

// clang-format off
struct RHIRenderTargetView  { NonNullPtr<RHITexture> texture; TextureViewDesc view; NonNullPtr<RHIView> rhiView; };
struct RHIDepthStencilView  { NonNullPtr<RHITexture> texture; TextureViewDesc view; NonNullPtr<RHIView> rhiView; };
struct RHITextureView       { NonNullPtr<RHITexture> texture; TextureViewDesc view; };
struct RHIBufferView        { NonNullPtr<RHIBuffer> buffer; BufferViewDesc view; };
struct RHIIndexBufferView   { NonNullPtr<RHIBuffer> buffer; IndexBufferViewDesc view; };
// clang-format on

struct RHIDrawResources
{
    InlineVector<RHIRenderTargetView, GMaxSimultaneousRenderTargetCount> renderTargets;
    std::optional<RHIDepthStencilView> depthStencil = std::nullopt;
};

} // namespace vex
