#pragma once

#include <type_traits>

namespace vex
{

template <class T>
struct RHIImplType;

class RHIObject
{
public:
    virtual ~RHIObject() = default;

    template <class Self>
    auto& Impl(this Self& self)
    {
        using Backend = RHIImplType<std::remove_const_t<Self>>::Type;
        return static_cast<std::conditional_t<std::is_const_v<Self>, const Backend, Backend>&>(self);
    }
};

} // namespace vex
