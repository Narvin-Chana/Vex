#include "RHIAccelerationStructure.h"

#include <Vex/RHI/RHIBuffer.h>

namespace vex
{

RHIAccelerationStructure::RHIAccelerationStructure(const AccelerationStructureDesc& desc)
    : desc(desc)
{
}

RHIAccelerationStructure::~RHIAccelerationStructure() = default;

} // namespace vex
