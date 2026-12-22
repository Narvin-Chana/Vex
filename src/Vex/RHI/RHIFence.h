#pragma once

#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIFence : public RHIObject
{
public:
    RHIFence(const RHIFence&) = delete;
    RHIFence& operator=(const RHIFence&) = delete;
    RHIFence(RHIFence&&) = delete;
    RHIFence& operator=(RHIFence&&) = delete;

    u64 nextSignalValue = 1;

#pragma region API-Specific
    u64 GetValue() const;
    // Blocks CPU until the GPU signals the requested fence value.
    void WaitOnCPU(u64 value) const;
    void SignalOnCPU(u64 value);
#pragma endregion

protected:
    RHIFence() = default;
};

} // namespace vex
