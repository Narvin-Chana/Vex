#pragma once

#include <Vex/Core/Barrier.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>

namespace vex
{

// clang-format off

// Defines how a resource was or will be used on the GPU, used for barrier purposes (both synchronization and layouts).
enum class Access : u32
{
    // Textures are created as undefined and must be transitioned to any other access on a graphics or compute queue
    // before being able to be used. This access is only valid as the previous access.
    Undefined       = 0,

    // Reads. Can be combined.
    IndirectRead    = 1 << 0,
    IndexRead       = 1 << 1,
    VertexRead      = 1 << 2,  // Vertex, mesh and amplification shaders.
    PixelRead       = 1 << 3,  // Pixel shaders.
    ComputeRead     = 1 << 4,  // Compute shaders.
    RayTracingRead  = 1 << 5,  // Raytracing shaders.
    CopyRead        = 1 << 6,
    DepthRead       = 1 << 7,
    BuildRead       = 1 << 8,  // Inputs of an acceleration structure build.

    // Writes. One at a time. Shader writes include reading.
    PixelWrite      = 1 << 9,
    ComputeWrite    = 1 << 10,
    RayTracingWrite = 1 << 11,
    ColorTarget     = 1 << 12,
    DepthWrite      = 1 << 13,
    CopyWrite       = 1 << 14,
    BuildWrite      = 1 << 15,

    // Mainly used for layout transitions.
    Present         = 1 << 16,

    AnyShaderRead   = VertexRead | PixelRead | ComputeRead | RayTracingRead,
};
VEX_ENUM_FLAG_BITS(Access);

// clang-format on

} // namespace vex