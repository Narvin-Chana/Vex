#pragma once

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Concepts.h>
#include <Vex/Core/Utility/Handle.h>

namespace vex
{

enum class ResourceMemoryLocality : u8
{
    GPUOnly,
    CPURead,
    CPUWrite,
};

struct BindlessHandle : Handle32<BindlessHandle>
{
};

inline constexpr BindlessHandle GInvalidBindlessHandle{};

} // namespace vex