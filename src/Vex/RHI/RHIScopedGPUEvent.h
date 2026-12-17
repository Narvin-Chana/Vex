#pragma once

#include <array>

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

class RHIScopedGPUEvent
{
public:
    RHIScopedGPUEvent(NonNullPtr<RHICommandList> commandList, const char* label, std::array<float, 3> color);
    ~RHIScopedGPUEvent();

    RHIScopedGPUEvent(const RHIScopedGPUEvent&) = delete;
    RHIScopedGPUEvent& operator=(const RHIScopedGPUEvent&) = delete;

private:
    NonNullPtr<RHICommandList> commandList;
};

} // namespace vex
