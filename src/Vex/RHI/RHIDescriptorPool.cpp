#include "RHIDescriptorPool.h"

#include <Vex/Core/Logger.h>

namespace vex
{

RHIDescriptorPool::RHIDescriptorPool(u32 size)
    : allocator({
          .generations = std::vector<u8>(size),
          .handles = FreeListAllocator(size),
      })
{
}

BindlessHandle RHIDescriptorPool::AllocateStaticDescriptor(DescriptorType descriptorType)
{
    auto& [generations, handles] = descriptorType == DescriptorType::Resource ? allocator : samplerAllocator;
    if (handles.freeIndices.empty())
    {
        // TODO(https://trello.com/c/uGignSlW): Add resizing, would require copying previous descriptors into the new
        // heap AND making sure the heap survives for atleast FrameBuffering frames. Resize(gpuHeap.size() * 2);
        VEX_LOG(Fatal, "Ran out of static descriptors...");
    }

    const u32 index = handles.Allocate();
    return BindlessHandle::CreateHandle(index, generations[index]);
}

void RHIDescriptorPool::FreeStaticDescriptor(DescriptorType descriptorType, BindlessHandle handle)
{
    VEX_ASSERT(IsValid(descriptorType, handle));
    auto& [generations, handles] = descriptorType == DescriptorType::Resource ? allocator : samplerAllocator;
    const u32 index = handle.GetIndex();
    generations[index]++;
    handles.Deallocate(index);
    // Clear out the resource from the slot to ensure that the GPU crashes if attempting to access this.
    CopyNullDescriptor(descriptorType, index);
}

bool RHIDescriptorPool::IsValid(DescriptorType descriptorType, BindlessHandle handle) const
{
    return handle.IsValid() &&
           handle.GetGeneration() == (descriptorType == DescriptorType::Resource ? allocator : samplerAllocator)
                                         .generations[handle.GetIndex()];
}

RHIBindlessDescriptor::RHIBindlessDescriptor(RHIDescriptorPool& descriptorPool)
    : descriptorPool(descriptorPool)
    , handle(descriptorPool.AllocateStaticDescriptor(DescriptorType::Resource))
{
}

RHIBindlessDescriptor::~RHIBindlessDescriptor()
{
    descriptorPool->FreeStaticDescriptor(DescriptorType::Resource, handle);
}

} // namespace vex
