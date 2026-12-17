#include "RHIBuffer.h"

#include <ranges>

#include <Vex/RHI/Bindings.h>
#include <Vex/RHI/RHIImpl/RHIAllocator.h>
#include <Vex/RHI/RHIImpl/RHIDescriptorPool.h>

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
    auto [it, inserted] = viewCache.try_emplace(view);
    if (inserted)
    {
        it->second = descriptorPool.AllocateStaticDescriptor(DescriptorType::Resource);
        AllocateBindlessHandle(descriptorPool, it->second, view);
    }
    return it->second;
}

void RHIBuffer::FreeBindlessHandles(RHIDescriptorPool& descriptorPool)
{
    for (const auto handle : viewCache | std::views::values)
    {
        descriptorPool.FreeStaticDescriptor(DescriptorType::Resource, handle);
    }
    viewCache.clear();
}

void RHIBuffer::FreeAllocation(RHIAllocator& allocator)
{
#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    allocator.FreeResource(allocation);
#endif
}

} // namespace vex