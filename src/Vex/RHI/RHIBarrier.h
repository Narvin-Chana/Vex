#pragma once

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/Barrier.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/Texture.h>

namespace vex
{

struct RHITextureBarrier
{
    NonNullPtr<RHITexture> texture;
    TextureSubresource subresource;
    GlobalBarrier barrier;
    TextureLayout srcLayout;
    TextureLayout dstLayout;
};

struct RHIBufferBarrier
{
    NonNullPtr<RHIBuffer> buffer;
    GlobalBarrier barrier;
};

} // namespace vex