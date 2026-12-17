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

void RHIAccelerationStructureBase::FreeAllocation()
{
    if (accelerationStructure)
    {
        accelerationStructure->FreeAllocation();
    }
}

} // namespace vex