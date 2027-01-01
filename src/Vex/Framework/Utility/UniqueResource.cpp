#include "UniqueResource.h"

#include <Vex/Core/Logger.h>
#include <Vex/Framework/Graphics.h>
#include <VexMacros.h>

namespace vex
{

extern Graphics* GGraphics;

namespace UniqueResource_Internal
{

void Destroy(const AccelerationStructure& accelerationStructure)
{
    VEX_CHECK(GGraphics, "A UniqueAccelerationStructure must be destroyed before Graphics.");
    GGraphics->DestroyAccelerationStructure(accelerationStructure);
}

void Destroy(const Buffer& buffer)
{
    VEX_CHECK(GGraphics, "A UniqueBuffer must be destroyed before Graphics.");
    GGraphics->DestroyBuffer(buffer);
}

void Destroy(const Texture& texture)
{
    VEX_CHECK(GGraphics, "A UniqueTexture must be destroyed before Graphics.");
    GGraphics->DestroyTexture(texture);
}

} // namespace UniqueResource_Internal

} // namespace vex
