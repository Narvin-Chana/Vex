#pragma once

#include <Vex/Core/Types.h>

namespace vex
{

enum class LoadOp : u8
{
    Load,
    Clear,
    // The previous contents are undefined, every pixel that is read later on must be written to.
    Discard,
};

enum class StoreOp : u8
{
    Store,
    // The contents are undefined after rendering.
    Discard,
};

} // namespace vex
