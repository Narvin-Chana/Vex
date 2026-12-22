#include "RHIBuffer.h"

#include <Vex/Core/Logger.h>

#include <Vex/RHI/RHIAllocator.h>

namespace vex
{

RHIBuffer::RHIBuffer(RHIAllocator& allocator, const BufferDesc& desc)
    : desc{ desc }
    , allocator{ allocator }
{
}

bool RHIBuffer::IsMappable() const
{
    return desc.memoryLocality == ResourceMemoryLocality::CPURead ||
           desc.memoryLocality == ResourceMemoryLocality::CPUWrite;
}

Span<byte> RHIBuffer::GetMappedData() const
{
    if (!IsMappable())
    {
        VEX_LOG(Warning, "Attempting to access mapped data on an non-mappable buffer...");
    }
    return mappedData;
}

RHIBuffer::~RHIBuffer()
{
#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    allocator->FreeResource(allocation);
#endif
}

} // namespace vex