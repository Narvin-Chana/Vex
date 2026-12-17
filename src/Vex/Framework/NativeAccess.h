#pragma once

#include <Vex/Framework/CommandContext.h>
#include <Vex/Framework/Graphics.h>

namespace vex
{

// Gives the native access functions (VexNative.h) the RHI objects behind the public types.
struct NativeAccess
{
    static RHI& GetRHI(Graphics& graphics)
    {
        return *graphics.rhi;
    }

    static RHIDescriptorPool& GetDescriptorPool(Graphics& graphics)
    {
        return *graphics.descriptorPool;
    }

    static RHITexture& GetTexture(Graphics& graphics, const Texture& texture)
    {
        return graphics.GetRHITexture(texture.handle);
    }

    static RHICommandList& GetCommandList(CommandContext& ctx)
    {
        return *ctx.cmdList;
    }
};

} // namespace vex
