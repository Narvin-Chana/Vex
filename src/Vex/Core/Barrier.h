#pragma once

#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>

namespace vex
{

// clang-format off

// Maps to VkPipelineStageFlags and D3D12_BARRIER_SYNC
enum class BarrierSync : u32
{
    None                       = 0,
    IndexInput                 = 1 << 0,
    // Vertex, mesh and amplification shaders.
    VertexShader               = 1 << 1,
    PixelShader                = 1 << 2,
    DepthStencil               = 1 << 3,
    ComputeShader              = 1 << 4,
    Copy                       = 1 << 5,
    RenderTarget               = 1 << 6,
    DrawIndirect               = 1 << 7,
    // Synchronize for raytracing GPU execution.
    RayTracing                 = 1 << 8,
    // Synchronize for building an acceleration structure.
    BuildAccelerationStructure = 1 << 9,
    AllCommands                = 1 << 10,
};
VEX_ENUM_FLAG_BITS(BarrierSync);

// Maps to VkAccessFlags and D3D12_BARRIER_ACCESS
enum class BarrierAccess : u16
{
    NoAccess                   = 0,
    IndirectCommandRead        = 1 << 0,
    IndexRead                  = 1 << 1,
    UniformRead                = 1 << 2,
    ShaderRead                 = 1 << 3,
    ShaderReadWrite            = 1 << 4,
    RenderTarget               = 1 << 5,
    DepthStencilRead           = 1 << 6,
    DepthStencilWrite          = 1 << 7,
    DepthStencilReadWrite      = DepthStencilRead | DepthStencilWrite,
    CopySource                 = 1 << 8,
    CopyDest                   = 1 << 9,
    AccelerationStructureRead  = 1 << 10,
    AccelerationStructureWrite = 1 << 11,
    // All "write" states.
    MemoryWrite                = 1 << 12,
};
VEX_ENUM_FLAG_BITS(BarrierAccess);

// clang-format on

// Maps to VkImageLayout and D3D12_BARRIER_LAYOUT
enum class TextureLayout : u8
{
    Undefined,
    GenericRead,             // Shader reads and copy source
    RenderTarget,            // Color render target
    DepthStencilRead,        // Depth/stencil read-only
    DepthStencilGenericRead, // Depth/stencil read-only, combined with shader reads or copy source
    DepthStencilWrite,       // Depth/stencil for writing
    ShaderRead,              // Shader read access
    ShaderReadWrite,         // Storage/UAV access
    CopySource,              // Copy source
    CopyDest,                // Copy destination
    Present,                 // Presentation
};

struct GlobalBarrier
{
    Flags<BarrierSync> srcSync;
    Flags<BarrierSync> dstSync;

    Flags<BarrierAccess> srcAccess;
    Flags<BarrierAccess> dstAccess;
};

} // namespace vex
