#include "RHITexture.h"

#include <Vex/Core/Resource.h>

#include <Vex/RHI/RHIAllocator.h>

namespace vex
{

RHITexture::~RHITexture()
{
    if (allocator)
    {
        allocator->FreeResource(allocation);
    }
}

} // namespace vex
