#include "RHIAccelerationStructure.h"

namespace vex
{

RHIAccelerationStructureBase::~RHIAccelerationStructureBase()
{
}

void RHIAccelerationStructureBase::FreeBindlessHandles(RHIDescriptorPool& descriptorPool)
{
    if (accelerationStructure)
    {
        accelerationStructure->FreeBindlessHandles(descriptorPool);
    }
}

void RHIAccelerationStructureBase::FreeAllocation(RHIAllocator& allocator)
{
    if (accelerationStructure)
    {
        accelerationStructure->FreeAllocation(allocator);
    }
}

} // namespace vex