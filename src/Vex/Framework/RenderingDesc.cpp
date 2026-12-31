#include "RenderingDesc.h"

#include <utility>

#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/Formattable.h>
#include <VexMacros.h>

namespace vex
{

namespace RenderingDesc_Internal
{

static void ValidateRTDSBinding(const TextureDesc& desc, u16 mip, u32 startDepthSlice, u32 depthSliceCount)
{
    VEX_CHECK(mip < desc.mips,
              "Invalid binding for texture \"{}\": Cannot bind a mip ({}) greater than the actual "
              "texture's mip "
              "count ({}).",
              desc.name,
              mip,
              desc.mips);

    VEX_CHECK(depthSliceCount > 0,
              "Invalid binding for texture \"{}\": Must bind at least one depth slice...",
              desc.name);

    if (desc.type != TextureType::Texture3D)
    {
        VEX_CHECK(startDepthSlice < desc.GetSliceCount(),
                  "Invalid binding for texture \"{}\": The start slice ({}) cannot be larger than the "
                  "actual texture's array size ({}).",
                  desc.name,
                  startDepthSlice,
                  desc.GetSliceCount());
        VEX_CHECK(startDepthSlice + depthSliceCount <= desc.GetSliceCount(),
                  "Invalid binding for texture \"{}\": The subresource accesses more slices than "
                  "available, startDepthSlice: {}, depthSliceCount: {},  texture slice count {}",
                  desc.name,
                  startDepthSlice,
                  depthSliceCount,
                  desc.GetSliceCount());
    }
    else
    {
        const u32 mipDepth = std::get<2>(TextureUtil::GetMipSize(desc, mip));
        VEX_CHECK(startDepthSlice < mipDepth,
                  "Invalid binding for texture \"{}\": The start depth slice ({}) cannot be larger than the "
                  "actual texture's depth ({}) for mip ({}).",
                  desc.name,
                  startDepthSlice,
                  mipDepth,
                  mip);
        VEX_CHECK(startDepthSlice + depthSliceCount <= mipDepth,
                  "Invalid binding for texture \"{}\": The subresource accesses more depth slices than "
                  "available, startDepthSlice: {}, depthSliceCount: {},  texture depth {} for mip {}",
                  desc.name,
                  startDepthSlice,
                  depthSliceCount,
                  mipDepth,
                  mip);
    }
}

} // namespace RenderingDesc_Internal

namespace BindingUtil
{

void ValidateRenderTargetBinding(const RenderTargetBinding& binding)
{
    const auto& texture = binding.texture;
    const auto& desc = texture.GetDesc();
    RenderingDesc_Internal::ValidateRTDSBinding(desc, binding.mip, binding.startDepthSlice, binding.depthSliceCount);
    VEX_CHECK(desc.usage.IsSet(TextureUsage::RenderTarget),
              "Invalid render target binding for texture \"{}\": Texture must have been created with flag "
              "TextureUsage::RenderTarget.",
              desc.name);

    VEX_CHECK(!FormatUtil::IsDepthOrDepthStencilFormat(desc.format),
              "Invalid render target binding for texture \"{}\": Depth-stencil formats must use a DepthStencilBinding.",
              desc.name);

    VEX_CHECK(
        !binding.isSRGB || FormatUtil::HasSRGBEquivalent(desc.format),
        "Invalid render target binding for texture \"{}\": Texture format ({}) does not allow for an SRGB binding.",
        desc.name,
        desc.format);
}

void ValidateDepthStencilBinding(const DepthStencilBinding& binding)
{
    const auto& texture = binding.texture;
    const auto& desc = texture.GetDesc();
    RenderingDesc_Internal::ValidateRTDSBinding(desc, binding.mip, binding.startDepthSlice, binding.depthSliceCount);

    VEX_CHECK(FormatUtil::IsDepthOrDepthStencilFormat(desc.format),
              "Invalid depth stencil binding for texture \"{}\": Texture cannot be bound as depth stencil due to it "
              "not having a depth or depth-stencil format.",
              desc.name);

    VEX_CHECK(desc.usage & TextureUsage::DepthStencil,
              "Invalid depth stencil binding for texture \"{}\": Texture format ({}) requires the depth stencil "
              "usage upon creation.",
              desc.name,
              desc.format);

    VEX_CHECK(binding.aspect.IsSet(TextureAspect::Depth) ||
                  (FormatUtil::IsDepthAndStencilFormat(desc.format) && binding.aspect.IsSet(TextureAspect::Stencil)),
              "Invalid depth stencil binding for texture \"{}\": Invalid aspect flags, a depth stencil binding can "
              "only have depth, stencil or depth-stencil aspects.",
              desc.name);

    VEX_CHECK(!binding.readOnlyDepth || (binding.depthLoadOp == LoadOp::Load && binding.depthStoreOp == StoreOp::Store),
              "Invalid depth stencil binding for texture \"{}\": Read-only depth must use LoadOp::Load and "
              "StoreOp::Store.",
              desc.name);
    VEX_CHECK(
        !binding.readOnlyStencil || (binding.stencilLoadOp == LoadOp::Load && binding.stencilStoreOp == StoreOp::Store),
        "Invalid depth stencil binding for texture \"{}\": Read-only stencil must use LoadOp::Load and "
        "StoreOp::Store.",
        desc.name);
}

void ValidateRenderingDesc(const RenderingDesc& renderingDesc)
{
    VEX_CHECK(!renderingDesc.renderTargets.empty() || renderingDesc.depthStencil,
              "Invalid draw resource bindings: At least one render target or depth-stencil must be bound.");
    VEX_CHECK(renderingDesc.renderTargets.size() <= GMaxSimultaneousRenderTargetCount,
              "Invalid draw resource bindings: Cannot bind more than {} render targets "
              "simultaneously. You attempted to "
              "bind {} render targets.",
              GMaxSimultaneousRenderTargetCount,
              renderingDesc.renderTargets.size());

    // Every bound texture and depth-stencil must have the same sliceCount (this is considered as a multi-render target
    // binding).
    std::optional<u32> sliceCount = std::nullopt;
    for (const RenderTargetBinding& rt : renderingDesc.renderTargets)
    {
        if (!sliceCount)
        {
            sliceCount = rt.depthSliceCount;
        }
        ValidateRenderTargetBinding(rt);
        VEX_CHECK(*sliceCount == rt.depthSliceCount,
                  "Invalid draw resource bindings: All textures in the binding (Render targets and depth-stencils) "
                  "must have the same slice counts.");
    }

    if (renderingDesc.depthStencil)
    {
        u32 depthStencilSliceCount = renderingDesc.depthStencil->depthSliceCount;
        if (!sliceCount)
        {
            sliceCount = depthStencilSliceCount;
        }
        ValidateDepthStencilBinding(*renderingDesc.depthStencil);
        VEX_CHECK(*sliceCount == depthStencilSliceCount,
                  "Invalid draw resource bindings: All textures in the binding (Render targets and depth-stencils) "
                  "must have the same slice counts.");
    }

    // Vulkan only clears the area shared by all targets, while DX12 clears each target entirely.
    std::optional<std::pair<u32, u32>> targetSize;
    bool hasClear = false;
    bool hasMismatchedSizes = false;
    const auto AddTarget = [&](const Texture& texture, u16 mip, bool isCleared)
    {
        const auto [width, height, depth] = TextureUtil::GetMipSize(texture.GetDesc(), mip);
        const std::pair size{ width, height };
        hasMismatchedSizes |= targetSize.value_or(size) != size;
        targetSize = size;
        hasClear |= isCleared;
    };
    for (const RenderTargetBinding& rt : renderingDesc.renderTargets)
    {
        AddTarget(rt.texture, rt.mip, rt.loadOp == LoadOp::Clear);
    }
    if (const DepthStencilBinding* ds = renderingDesc.depthStencil)
    {
        AddTarget(ds->texture, ds->mip, ds->depthLoadOp == LoadOp::Clear || ds->stencilLoadOp == LoadOp::Clear);
    }
    VEX_CHECK(!hasClear || !hasMismatchedSizes,
              "Invalid draw resource bindings: All render targets and depth-stencils must have the same size when "
              "using LoadOp::Clear.");
}

} // namespace BindingUtil

} // namespace vex
