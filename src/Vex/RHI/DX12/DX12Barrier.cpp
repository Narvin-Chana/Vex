#include "DX12Barrier.h"

#include <utility>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/Formattable.h>
#include <VexMacros.h>

namespace vex::dx12
{

D3D12_BARRIER_SYNC BarrierSyncToDX12(Flags<BarrierSync> barrierSync)
{
    using enum BarrierSync;

    D3D12_BARRIER_SYNC sync = D3D12_BARRIER_SYNC_NONE;
    if (barrierSync & IndexInput)
        sync |= D3D12_BARRIER_SYNC_INDEX_INPUT;
    if (barrierSync & VertexShader)
        sync |= D3D12_BARRIER_SYNC_VERTEX_SHADING;
    if (barrierSync & PixelShader)
        sync |= D3D12_BARRIER_SYNC_PIXEL_SHADING;
    if (barrierSync & DepthStencil)
        sync |= D3D12_BARRIER_SYNC_DEPTH_STENCIL;
    if (barrierSync & ComputeShader)
        sync |= D3D12_BARRIER_SYNC_COMPUTE_SHADING;
    if (barrierSync & Copy)
        sync |= D3D12_BARRIER_SYNC_COPY;
    if (barrierSync & RenderTarget)
        sync |= D3D12_BARRIER_SYNC_RENDER_TARGET;
    if (barrierSync & DrawIndirect)
        sync |= D3D12_BARRIER_SYNC_EXECUTE_INDIRECT;
    if (barrierSync & RayTracing)
        sync |= D3D12_BARRIER_SYNC_RAYTRACING;
    if (barrierSync & BuildAccelerationStructure)
        sync |= D3D12_BARRIER_SYNC_BUILD_RAYTRACING_ACCELERATION_STRUCTURE;
    if (barrierSync & AllCommands)
        sync |= D3D12_BARRIER_SYNC_ALL;
    return sync;
}

D3D12_BARRIER_ACCESS BarrierAccessToDX12(Flags<BarrierAccess> barrierAccess, QueueType queueType)
{
    using enum BarrierAccess;

    if (barrierAccess == NoAccess)
        return D3D12_BARRIER_ACCESS_NO_ACCESS;

    D3D12_BARRIER_ACCESS access = D3D12_BARRIER_ACCESS_COMMON;
    if (barrierAccess & IndirectCommandRead)
        access |= D3D12_BARRIER_ACCESS_INDIRECT_ARGUMENT;
    if (barrierAccess & IndexRead)
        access |= D3D12_BARRIER_ACCESS_INDEX_BUFFER;
    if (barrierAccess & UniformRead)
        access |= D3D12_BARRIER_ACCESS_CONSTANT_BUFFER;
    if (barrierAccess & ShaderRead)
        access |= D3D12_BARRIER_ACCESS_SHADER_RESOURCE;
    if (barrierAccess & ShaderReadWrite)
        access |= D3D12_BARRIER_ACCESS_UNORDERED_ACCESS;
    if (barrierAccess & RenderTarget)
        access |= D3D12_BARRIER_ACCESS_RENDER_TARGET;
    // DEPTH_STENCIL_READ is incompatible with the DEPTH_STENCIL_WRITE layout; write access already allows reads.
    if (barrierAccess & DepthStencilWrite)
        access |= D3D12_BARRIER_ACCESS_DEPTH_STENCIL_WRITE;
    else if (barrierAccess & DepthStencilRead)
        access |= D3D12_BARRIER_ACCESS_DEPTH_STENCIL_READ;
    if (barrierAccess & CopySource)
        access |= D3D12_BARRIER_ACCESS_COPY_SOURCE;
    if (barrierAccess & CopyDest)
        access |= D3D12_BARRIER_ACCESS_COPY_DEST;
    if (barrierAccess & AccelerationStructureRead)
        access |= D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_READ;
    if (barrierAccess & AccelerationStructureWrite)
        access |= D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_WRITE;
    if (barrierAccess & MemoryWrite)
    {
        // OR of all the accesses which could cause buffer writes.
        access |= D3D12_BARRIER_ACCESS_COPY_DEST;
        if (queueType != QueueType::Copy)
        {
            access |=
                D3D12_BARRIER_ACCESS_RAYTRACING_ACCELERATION_STRUCTURE_WRITE | D3D12_BARRIER_ACCESS_UNORDERED_ACCESS;
        }
    }
    return access;
}

D3D12_BARRIER_LAYOUT TextureLayoutToDX12(TextureLayout textureLayout)
{
    using enum TextureLayout;

    switch (textureLayout)
    {
    case Undefined:
        return D3D12_BARRIER_LAYOUT_UNDEFINED;
    case GenericRead:
        return D3D12_BARRIER_LAYOUT_GENERIC_READ;
    case RenderTarget:
        return D3D12_BARRIER_LAYOUT_RENDER_TARGET;
    case DepthStencilRead:
        return D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_READ;
    case DepthStencilGenericRead:
        return D3D12_BARRIER_LAYOUT_DIRECT_QUEUE_GENERIC_READ;
    case DepthStencilWrite:
        return D3D12_BARRIER_LAYOUT_DEPTH_STENCIL_WRITE;
    case ShaderRead:
        return D3D12_BARRIER_LAYOUT_SHADER_RESOURCE;
    case ShaderReadWrite:
        return D3D12_BARRIER_LAYOUT_UNORDERED_ACCESS;
    case CopySource:
        return D3D12_BARRIER_LAYOUT_COPY_SOURCE;
    case CopyDest:
        return D3D12_BARRIER_LAYOUT_COPY_DEST;
    case Present:
        return D3D12_BARRIER_LAYOUT_PRESENT;
    default:
        VEX_LOG(Fatal, "Unsupported BarrierAccess type.");
        std::unreachable();
    }
}

} // namespace vex::dx12