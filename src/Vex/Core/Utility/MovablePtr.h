#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

namespace vex
{

template <class T>
class MovablePtr
{
public:
    MovablePtr() = default;
    MovablePtr(T* ptr)
        : ptr(ptr)
    {
    }
    MovablePtr(NonNullPtr<T> ptr)
        : ptr(&*ptr)
    {
    }

    MovablePtr(MovablePtr&& other) noexcept
        : ptr(std::exchange(other.ptr, nullptr))
    {
    }
    MovablePtr& operator=(MovablePtr&& other) noexcept
    {
        ptr = std::exchange(other.ptr, nullptr);
        return *this;
    }
    MovablePtr(const MovablePtr&) = delete;
    MovablePtr& operator=(const MovablePtr&) = delete;

    T* operator->() const
    {
        VEX_ASSERT(ptr, "Use of a moved-from object.");
        return ptr;
    }
    T& operator*() const
    {
        VEX_ASSERT(ptr, "Use of a moved-from object.");
        return *ptr;
    }
    explicit operator bool() const
    {
        return ptr != nullptr;
    }
    T* get() const
    {
        return ptr;
    }

private:
    T* ptr = nullptr;
};

} // namespace vex
