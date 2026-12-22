#include "ResourceHandles.h"

#include <Vex/Framework/Graphics.h>

#include <Vex/RHI/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHITexture.h>

namespace vex
{

extern Graphics* GGraphics;

const BufferDesc& Buffer::GetDesc() const
{
    return GGraphics->GetRHIBuffer(handle).GetDesc();
}

const TextureDesc& Texture::GetDesc() const
{
    return GGraphics->GetRHITexture(handle).GetDesc();
}

const AccelerationStructureDesc& AccelerationStructure::GetDesc() const
{
    return GGraphics->GetRHIAccelerationStructure(handle).GetDesc();
}

} // namespace vex
