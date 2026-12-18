#pragma once

#include <Vex/Core/Resource.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIView : public RHIObject
{
public:
    ~RHIView() override;

    RHIView(const RHIView&) = delete;
    RHIView& operator=(const RHIView&) = delete;
    RHIView(RHIView&&) = delete;
    RHIView& operator=(RHIView&&) = delete;

    // Invalid for render target and depth stencil views.
    [[nodiscard]] BindlessHandle GetBindlessHandle() const
    {
        return bindlessHandle;
    }

protected:
    RHIView() = default;

    void AllocateBindlessHandle(RHIDescriptorPool& pool);

    RHIDescriptorPool* descriptorPool{};
    BindlessHandle bindlessHandle = GInvalidBindlessHandle;
};

} // namespace vex
