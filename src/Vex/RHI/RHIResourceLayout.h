#pragma once

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIResourceLayout : public RHIObject
{
public:
    RHIResourceLayout(const RHIResourceLayout&) = delete;
    RHIResourceLayout& operator=(const RHIResourceLayout&) = delete;
    RHIResourceLayout(RHIResourceLayout&&) = delete;
    RHIResourceLayout& operator=(RHIResourceLayout&&) = delete;

protected:
    RHIResourceLayout() = default;
};

} // namespace vex
