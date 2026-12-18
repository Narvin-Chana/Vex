#pragma once

#include <Vex/RHI/RHIDescriptorPool.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIBufferView : public RHIObject
{
public:
    RHIBufferView(const RHIBufferView&) = delete;
    RHIBufferView& operator=(const RHIBufferView&) = delete;
    RHIBufferView(RHIBufferView&&) = delete;
    RHIBufferView& operator=(RHIBufferView&&) = delete;

    [[nodiscard]] BindlessHandle GetBindlessHandle() const
    {
        return bindlessDescriptor.GetHandle();
    }

protected:
    explicit RHIBufferView(RHIDescriptorPool& descriptorPool)
        : bindlessDescriptor(descriptorPool)
    {
    }

    RHIBindlessDescriptor bindlessDescriptor;
};

} // namespace vex
