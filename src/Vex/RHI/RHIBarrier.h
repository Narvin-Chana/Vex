#pragma once

#include <Vex/Core/Logger.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/Texture.h>

namespace vex
{

// Maps to VkPipelineStageFlags and D3D12_BARRIER_SYNC
enum class BarrierSync : u8
{
    None,
    VertexInput,
    VertexShader,
    TessellationControl,
    TessellationEvaluation,
    GeometryShader,
    PixelShader,
    EarlyFragment,
    LateFragment,
    DepthStencil,
    ComputeShader,
    Copy,
    RenderTarget,
    DrawIndirect,
    // Synchronize for raytracing GPU execution.
    RayTracing,
    // Synchronize for building an acceleration structure.
    BuildAccelerationStructure,
    AllGraphics,
    AllCommands,
    // Supported only in Vulkan, is mapped to Copy in DX12.
    Blit,
    // Supported only in Vulkan, is mapped to All in DX12
    Clear,
};

// Maps to VkAccessFlags and D3D12_BARRIER_ACCESS
enum class BarrierAccess : u8
{
    NoAccess,
    IndirectCommandRead,
    VertexInputRead,
    UniformRead,
    ShaderRead,
    ShaderReadWrite,
    RenderTarget,
    DepthStencilRead,
    DepthStencilWrite,
    DepthStencilReadWrite,
    CopySource,
    CopyDest,
    AccelerationStructureRead,
    AccelerationStructureWrite,
    // All "read" states.
    MemoryRead,
    // All "write" states.
    MemoryWrite,
};

// Maps to VkImageLayout and D3D12_BARRIER_LAYOUT
enum class TextureLayout : u8
{
    Undefined,
    Common,            // General purpose (maps to VK_GENERAL, D3D12_COMMON)
    RenderTarget,      // Color render target
    DepthStencilRead,  // Depth/stencil read-only
    DepthStencilWrite, // Depth/stencil for writing
    ShaderRead,        // Shader read access
    ShaderReadWrite,   // Storage/UAV access
    CopySource,        // Copy source
    CopyDest,          // Copy destination
    Present,           // Presentation
};

struct GlobalBarrier
{
    BarrierSync srcSync;
    BarrierSync dstSync;

    BarrierAccess srcAccess;
    BarrierAccess dstAccess;
};

struct RHITextureBarrier
{
    NonNullPtr<RHITexture> texture;
    TextureSubresource subresource;
    GlobalBarrier barrier;
    TextureLayout srcLayout;
    TextureLayout dstLayout;
};

struct RHIBufferBarrier
{
    NonNullPtr<RHIBuffer> buffer;
    GlobalBarrier barrier;
};

// Layout can be interpreted from certain access values.
inline TextureLayout AccessToTextureLayout(BarrierAccess access)
{
    switch (access)
    {
    case BarrierAccess::ShaderRead:
        return TextureLayout::ShaderRead;
    case BarrierAccess::ShaderReadWrite:
        return TextureLayout::ShaderReadWrite;
    case BarrierAccess::RenderTarget:
        return TextureLayout::RenderTarget;
    case BarrierAccess::DepthStencilRead:
        return TextureLayout::DepthStencilRead;
    case BarrierAccess::DepthStencilWrite:
    case BarrierAccess::DepthStencilReadWrite:
        return TextureLayout::DepthStencilWrite;
    case BarrierAccess::CopySource:
        return TextureLayout::CopySource;
    case BarrierAccess::CopyDest:
        return TextureLayout::CopyDest;
    default:
        VEX_LOG(Fatal, "Cannot deduce the texture layout from your provided access: {}", access);
        std::unreachable();
    }
}

inline bool IsWriteAccess(BarrierAccess access)
{
    using enum BarrierAccess;
    switch (access)
    {
    case ShaderReadWrite:
    case RenderTarget:
    case DepthStencilWrite:
    case DepthStencilReadWrite:
    case CopyDest:
    case AccelerationStructureWrite:
    case MemoryWrite:
        return true;
    default:
        return false;
    }
};

} // namespace vex