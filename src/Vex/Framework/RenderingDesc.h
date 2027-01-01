#pragma once

#include <optional>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/RenderingOps.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Framework/ResourceHandles.h>

namespace vex
{

struct RenderTargetBinding
{
    // The texture to bind.
    Texture texture;
    // Which mip to write-to.
    u16 mip = 0;
    // Offset to apply to the start depth/slice (depends on if the texture is 2DArray/Cube/CubeArray or 3D).
    u32 startDepthSlice = 0;
    // Number of depth/slices to bind.
    u32 depthSliceCount = 1;
    // Determines if the render target output should use the hardware SRGB format.
    bool isSRGB = false;
    // Determines what operation to apply when loading the render target.
    LoadOp loadOp = LoadOp::Load;
    // Determines what operation to apply when storing the rendered data.
    StoreOp storeOp = StoreOp::Store;
    // Value used by LoadOp::Clear, defaults to the clear value of the texture.
    std::optional<TextureClearValue> clearValue;
};

struct DepthStencilBinding
{
    // The texture to bind.
    Texture texture;
    // Which mip to write-to.
    u16 mip = 0;
    // Offset to apply to the start depth/slice (depends on if the texture is 2DArray/Cube/CubeArray or 3D).
    u32 startDepthSlice = 0;
    // Number of depth/slices to bind.
    u32 depthSliceCount = 1;
    // Which depth-stencil aspects to bind.
    Flags<TextureAspect> aspect = TextureAspect::All;
    // Determines what operations to apply when loading the depth.
    LoadOp depthLoadOp = LoadOp::Load;
    // Determines what operations to apply when storing the depth.
    StoreOp depthStoreOp = StoreOp::Store;
    // Determines what operations to apply when loading the stencil, ignored if the format has no stencil.
    LoadOp stencilLoadOp = LoadOp::Load;
    // Determines what operations to apply when storing the stencil, ignored if the format has no stencil.
    StoreOp stencilStoreOp = StoreOp::Store;
    // Determines if depth is read-only.
    bool readOnlyDepth = false;
    // Determines if the stencil is read-only.
    bool readOnlyStencil = false;
    // Value used by LoadOp::Clear, if not specified defaults to the clear value of the texture.
    std::optional<TextureClearValue> clearValue;
};

struct RenderingDesc
{
    // Which textures to render to.
    Span<const RenderTargetBinding> renderTargets;
    // Depth(-stencil) buffer to use for depth testing (optional).
    const DepthStencilBinding* depthStencil = nullptr;
};

namespace BindingUtil
{

void ValidateRenderTargetBinding(const RenderTargetBinding& binding);
void ValidateDepthStencilBinding(const DepthStencilBinding& binding);
void ValidateRenderingDesc(const RenderingDesc& renderingDesc);

} // namespace BindingUtil

} // namespace vex
