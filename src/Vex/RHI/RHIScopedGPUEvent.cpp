#include "RHIScopedGPUEvent.h"

#include <Vex/RHI/RHICommandList.h>

namespace vex
{

RHIScopedGPUEvent::RHIScopedGPUEvent(NonNullPtr<RHICommandList> commandList,
                                     const char* label,
                                     std::array<float, 3> color)
    : commandList{ commandList }
{
    commandList->BeginEvent(label, color);
}

RHIScopedGPUEvent::~RHIScopedGPUEvent()
{
    commandList->EndEvent();
}

} // namespace vex
