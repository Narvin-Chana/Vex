#include "RHITimestampQueryPool.h"

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIBuffer.h>

namespace vex
{

RHITimestampQueryPool::RHITimestampQueryPool(RHI& rhi)
    : timestampBuffer{ rhi.CreateBuffer({ .name = "TimestampQueryReadback",
                                          .byteSize = sizeof(u64) * MaxQueryCount * 2,
                                          .usage = BufferUsage::ShaderRead,
                                          .memoryLocality = ResourceMemoryLocality::CPURead }) }
    , rhi{ rhi }
{
}

RHITimestampQueryPool::~RHITimestampQueryPool() = default;

RHIBuffer& RHITimestampQueryPool::GetTimestampBuffer()
{
    return *timestampBuffer;
}

} // namespace vex
