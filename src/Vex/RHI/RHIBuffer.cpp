#include "RHIBuffer.h"

#include <ranges>

#include <Vex/Core/Logger.h>

#include <Vex/RHI/RHIAllocator.h>
#include <Vex/RHI/RHIDescriptorPool.h>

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

BindlessHandle RHIBuffer::GetOrCreateBindlessView(const BufferViewDesc& view, RHIDescriptorPool& descriptorPool)
{
    bindlessPool = &descriptorPool;
    auto [it, inserted] = viewCache.try_emplace(view);
    if (inserted)
    {
        it->second = descriptorPool.AllocateStaticDescriptor(DescriptorType::Resource);
        AllocateBindlessHandle(descriptorPool, it->second, view);
    }
    return it->second;
}

RHIBuffer::~RHIBuffer()
{
    for (const BindlessHandle handle : viewCache | std::views::values)
    {
        bindlessPool->FreeStaticDescriptor(DescriptorType::Resource, handle);
    }
#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    allocator->FreeResource(allocation);
#endif
}

} // namespace vex