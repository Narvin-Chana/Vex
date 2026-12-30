#pragma once

#include <Vex/Core/Barrier.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Framework/Access.h>

namespace vex
{

struct AccessScope
{
    Flags<BarrierSync> sync;
    Flags<BarrierAccess> access;

    constexpr bool operator==(const AccessScope&) const = default;
};

struct AccessUtils
{
    static AccessScope GetTextureScope(Flags<Access> access, QueueType queueType);
    static AccessScope GetBufferScope(Flags<Access> access, QueueType queueType);
    static AccessScope GetAccelerationStructureScope(Flags<Access> access, QueueType queueType);

    static TextureLayout GetTextureLayout(Flags<Access> access);
};

} // namespace vex
