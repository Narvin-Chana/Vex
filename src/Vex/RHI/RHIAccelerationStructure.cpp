#include "RHIAccelerationStructure.h"

namespace vex
{

void RHIAccelerationStructure::FreeBindlessHandles(RHIDescriptorPool& descriptorPool)
{
    if (accelerationStructure)
    {
        accelerationStructure->FreeBindlessHandles(descriptorPool);
    }
}

void RHIAccelerationStructure::FreeAllocation()
{
    if (accelerationStructure)
    {
        accelerationStructure->FreeAllocation();
    }
}

} // namespace vex
