#pragma once

#include <array>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

class ScopedGPUEvent
{
public:
    ~ScopedGPUEvent();

    ScopedGPUEvent(const ScopedGPUEvent&) = delete;
    ScopedGPUEvent& operator=(const ScopedGPUEvent&) = delete;

private:
    ScopedGPUEvent(RHICommandList& commandList, const char* label, std::array<float, 3> color);

    RHICommandList& commandList;
    friend class CommandContext;
};

} // namespace vex
