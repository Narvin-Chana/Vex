#include "RHIAccelerationStructure.h"

#include <Vex/RHI/RHIBuffer.h>

namespace vex
{

RHIAccelerationStructure::RHIAccelerationStructure(const AccelerationStructureDesc& desc)
    : desc(desc)
{
}

RHIAccelerationStructure::~RHIAccelerationStructure() = default;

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
