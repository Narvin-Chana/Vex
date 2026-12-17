#pragma once

#include <string>

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Core/Utility/Handle.h>
#include <Vex/Core/Utility/Hash.h>

namespace vex
{

struct AccelerationStructureHandle : Handle64<AccelerationStructureHandle>
{
};

inline constexpr AccelerationStructureHandle GInvalidASHandle{};

enum class ASType : u8
{
    BottomLevel, // BLAS, represents the different geometry.
    TopLevel,    // TLAS, represents instances (with transforms) for specific BLAS.
};

// clang-format off

// Flags for Acceleration Structure building. Currently most of these are not yet implemented.
enum class ASBuild : u8
{
    None			= 0,
    AllowUpdate		= 1 << 0,	// Allows for incremental updates to the AccelerationStructure.
    AllowCompaction = 1 << 1,	// Allows for acceleration structure compaction to save memory.
    PreferFastTrace = 1 << 2,	// Optimizes building for raytracing performance. Incompatible with PreferFastBuild.
    PreferFastBuild = 1 << 3,	// Optimizes building for build-speed. Incompatible with PreferFastTrace.
    MinimizeMemory	= 1 << 4,	// Minimizes memory usage.
    // TODO(https://trello.com/c/LIEtASpP): Updating AS is not currently supported.
    PerformUpdate   = 1 << 5,   // Allows for updating the AS.
};
VEX_ENUM_FLAG_BITS(ASBuild);

// clang-format on

struct AABB
{
    float minX, minY, minZ;
    float maxX, maxY, maxZ;
};

enum class ASGeometryType : u8
{
    // Geometry is defined as vertex buffers/index buffers.
    Triangles,
    // Geometry is defined as an Axis-Aligned Bounding Box.
    // !! Requires an Intersection shader in your ray tracing pipeline !!
    // The SBT hit group for AABB instances must include an Intersection shader, otherwise ray tracing will fail at
    // dispatch time.
    AABBs,
};

// clang-format off

enum class ASGeometry : u8
{
    None						= 0,
    Opaque						= 1 << 0,	// This means AnyHit shaders will not be invoked.
    NoDuplicateAnyHitInvocation = 1 << 1,	// Guarantees single AnyHit invocations.
};
VEX_ENUM_FLAG_BITS(ASGeometry);

enum class ASInstance : u8
{
    None						  = 0,
    TriangleCullDisable			  = 1 << 0,
    TriangleFrontCounterClockwise = 1 << 1,
    ForceOpaque                   = 1 << 2,
    ForceNonOpaque                = 1 << 3,
    // TODO(https://trello.com/c/YPn5ypzR): Opacity Micro-Maps flags.
};
VEX_ENUM_FLAG_BITS(ASInstance);

// clang-format on

struct AccelerationStructureDesc
{
    std::string name;
    ASType type;
    Flags<ASBuild> buildFlags = ASBuild::PreferFastTrace;

    constexpr bool operator==(const AccelerationStructureDesc&) const = default;
};

struct AccelerationStructure
{
    AccelerationStructureHandle handle;
    AccelerationStructureDesc desc;

    constexpr bool operator==(const AccelerationStructure&) const = default;
};

} // namespace vex

// clang-format off

VEX_MAKE_HASHABLE(vex::AccelerationStructureDesc,
    VEX_HASH_COMBINE(seed, obj.name);
    VEX_HASH_COMBINE(seed, obj.type);
    VEX_HASH_COMBINE(seed, obj.buildFlags);
);

VEX_MAKE_HASHABLE(vex::AccelerationStructure,
    VEX_HASH_COMBINE(seed, obj.handle);
    VEX_HASH_COMBINE(seed, obj.desc);
);

// clang-format on
