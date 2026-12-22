#pragma once

#include <optional>

#include <Vex/Core/Containers/InlineVector.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/RenderingOps.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

struct RHIBufferRange
{
    NonNullPtr<RHIBuffer> buffer;
    u64 byteOffset = 0;
    u64 byteSize = 0;
    u32 strideByteSize = 0;

    [[nodiscard]] u32 GetElementCount() const
    {
        VEX_ASSERT(strideByteSize != 0);
        return static_cast<u32>(byteSize / strideByteSize);
    }
};

struct RHIRenderTarget
{
    NonNullPtr<RHITextureView> view;
    LoadOp loadOp = LoadOp::Load;
    StoreOp storeOp = StoreOp::Store;
    TextureClearValue clearValue;
};

struct RHIDepthStencil
{
    NonNullPtr<RHITextureView> view;
    LoadOp depthLoadOp = LoadOp::Load;
    StoreOp depthStoreOp = StoreOp::Store;
    LoadOp stencilLoadOp = LoadOp::Load;
    StoreOp stencilStoreOp = StoreOp::Store;
    TextureClearValue clearValue;
};

struct RHIDrawResources
{
    InlineVector<RHIRenderTarget, GMaxSimultaneousRenderTargetCount> renderTargets;
    std::optional<RHIDepthStencil> depthStencil;
};

} // namespace vex
