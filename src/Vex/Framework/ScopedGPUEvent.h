#pragma once

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIImpl/RHIScopedGPUEvent.h>

namespace vex
{

class ScopedGPUEvent
{
    ScopedGPUEvent(RHIScopedGPUEvent&& marker)
        : marker{ std::move(marker) }
    {
    }
    RHIScopedGPUEvent marker;
    friend class CommandContext;
};

} // namespace vex
