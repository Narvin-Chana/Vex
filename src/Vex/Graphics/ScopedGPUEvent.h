#pragma once

#include <Vex/RHI/RHIImpl/RHIScopedGPUEvent.h>

#include <Vex/RHI/RHIFwd.h>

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
