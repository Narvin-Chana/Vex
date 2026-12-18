#pragma once

#include <Vex/Framework/CommandContext.h>
#include <Vex/Framework/Graphics.h>

namespace vex
{

struct NativeAccess
{
    static RHI& GetRHI(Graphics& graphics)
    {
        return *graphics.rhi;
    }

    static RHITextureView& GetView(Graphics& graphics, const Texture& texture, const TextureViewDesc& viewDesc)
    {
        return graphics.GetRHIView(texture.handle, viewDesc);
    }

    static RHICommandList& GetCommandList(CommandContext& ctx)
    {
        return *ctx.cmdList;
    }
};

} // namespace vex
