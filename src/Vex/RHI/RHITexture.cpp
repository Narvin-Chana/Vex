#include "RHITexture.h"

#include <Vex/Core/Resource.h>

#include <Vex/RHI/RHIAllocator.h>

namespace vex
{

RHITexture::~RHITexture()
{
#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    if (allocator)
    {
        allocator->FreeResource(allocation);
    }
#endif
}

} // namespace vex
