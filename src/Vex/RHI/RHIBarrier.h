#pragma once

#include <Vex/Core/Barrier.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>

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