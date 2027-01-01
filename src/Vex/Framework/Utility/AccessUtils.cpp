#include "AccessUtils.h"

#include <bit>

#include <Vex/Core/Logger.h>
#include <VexMacros.h>

namespace vex
{

namespace AccessUtils_Internal
{

static constexpr Flags<Access> AnyShaderWrite = Access::PixelWrite | Access::ComputeWrite | Access::RayTracingWrite;
static constexpr Flags<Access> AnyWrite =
    AnyShaderWrite | Access::ColorTarget | Access::DepthWrite | Access::CopyWrite | Access::BuildWrite;

static constexpr Flags<Access> TextureAccesses = AnyShaderWrite | Access::AnyShaderRead | Access::CopyRead |
                                                 Access::CopyWrite | Access::ColorTarget | Access::DepthRead |
                                                 Access::DepthWrite | Access::Present;
static constexpr Flags<Access> BufferAccesses = AnyShaderWrite | Access::AnyShaderRead | Access::IndirectRead |
                                                Access::IndexRead | Access::CopyRead | Access::CopyWrite |
                                                Access::BuildRead;
static constexpr Flags<Access> AccelerationStructureAccesses =
    Access::AnyShaderRead | Access::BuildRead | Access::BuildWrite;

static void ValidateAccess(Flags<Access> access, Flags<Access> validAccesses)
{
    VEX_CHECK(!(access & ~validAccesses), "The access is not supported by this type of resource.");
    VEX_CHECK(!(access & AnyWrite) || std::has_single_bit(access.data),
              "A write access cannot be combined with any other access.");
    VEX_CHECK(!(access & Access::Present) || access == Access::Present,
              "The present access cannot be combined with any other access.");
}

static Flags<Access> RemoveUnsupportedAccesses(Flags<Access> access, QueueType queueType)
{
    static constexpr Flags<Access> CopyQueueAccesses = Access::CopyRead | Access::CopyWrite | Access::Present;
    static constexpr Flags<Access> ComputeQueueAccesses =
        CopyQueueAccesses | Access::IndirectRead | Access::ComputeRead | Access::ComputeWrite | Access::RayTracingRead |
        Access::RayTracingWrite | Access::BuildRead | Access::BuildWrite;

    switch (queueType)
    {
    case QueueType::Copy:
        return access & CopyQueueAccesses;
    case QueueType::Compute:
        return access & ComputeQueueAccesses;
    default:
        return access;
    }
}

static Flags<BarrierSync> GetSync(Flags<Access> access)
{
    Flags<BarrierSync> sync;
    if (access & Access::IndirectRead)
        sync |= BarrierSync::DrawIndirect;
    if (access & Access::IndexRead)
        sync |= BarrierSync::IndexInput;
    if (access & Access::VertexRead)
        sync |= BarrierSync::VertexShader;
    if (access & (Access::PixelRead | Access::PixelWrite))
        sync |= BarrierSync::PixelShader;
    if (access & (Access::ComputeRead | Access::ComputeWrite))
        sync |= BarrierSync::ComputeShader;
    if (access & (Access::RayTracingRead | Access::RayTracingWrite))
        sync |= BarrierSync::RayTracing;
    // The present texture is copied to the back buffer.
    if (access & (Access::CopyRead | Access::CopyWrite | Access::Present))
        sync |= BarrierSync::Copy;
    if (access & Access::ColorTarget)
        sync |= BarrierSync::RenderTarget;
    if (access & (Access::DepthRead | Access::DepthWrite))
        sync |= BarrierSync::DepthStencil;
    if (access & (Access::BuildRead | Access::BuildWrite))
        sync |= BarrierSync::BuildAccelerationStructure;
    return sync;
}

} // namespace AccessUtils_Internal

AccessScope AccessUtils::GetTextureScope(Flags<Access> access, QueueType queueType)
{
    using namespace AccessUtils_Internal;
    ValidateAccess(access, TextureAccesses);

    if (access == Access::Undefined)
    {
        return { .sync = BarrierSync::AllCommands, .access = BarrierAccess::NoAccess };
    }

    access = RemoveUnsupportedAccesses(access, queueType);

    AccessScope scope{ .sync = GetSync(access) };
    if (access & Access::AnyShaderRead)
        scope.access |= BarrierAccess::ShaderRead;
    if (access & AnyShaderWrite)
        scope.access |= BarrierAccess::ShaderReadWrite;
    if (access & (Access::CopyRead | Access::Present))
        scope.access |= BarrierAccess::CopySource;
    if (access & Access::CopyWrite)
        scope.access |= BarrierAccess::CopyDest;
    if (access & Access::ColorTarget)
        scope.access |= BarrierAccess::RenderTarget;
    if (access & Access::DepthRead)
        scope.access |= BarrierAccess::DepthStencilRead;
    if (access & Access::DepthWrite)
        scope.access |= BarrierAccess::DepthStencilReadWrite;
    return scope;
}

AccessScope AccessUtils::GetBufferScope(Flags<Access> access, QueueType queueType)
{
    using namespace AccessUtils_Internal;
    ValidateAccess(access, BufferAccesses);

    if (access == Access::Undefined)
    {
        return { .sync = BarrierSync::AllCommands, .access = BarrierAccess::MemoryWrite };
    }

    access = RemoveUnsupportedAccesses(access, queueType);

    AccessScope scope{ .sync = GetSync(access) };
    if (access & Access::IndirectRead)
        scope.access |= BarrierAccess::IndirectCommandRead;
    if (access & Access::IndexRead)
        scope.access |= BarrierAccess::IndexRead;
    if (access & Access::AnyShaderRead)
        scope.access |= BarrierAccess::ShaderRead | BarrierAccess::UniformRead;
    if (access & AnyShaderWrite)
        scope.access |= BarrierAccess::ShaderReadWrite;
    if (access & Access::CopyRead)
        scope.access |= BarrierAccess::CopySource;
    if (access & Access::CopyWrite)
        scope.access |= BarrierAccess::CopyDest;
    if (access & Access::BuildRead)
        scope.access |= BarrierAccess::ShaderRead;
    return scope;
}

AccessScope AccessUtils::GetAccelerationStructureScope(Flags<Access> access, QueueType queueType)
{
    using namespace AccessUtils_Internal;
    ValidateAccess(access, AccelerationStructureAccesses);

    if (access == Access::Undefined)
    {
        return { .sync = BarrierSync::AllCommands, .access = BarrierAccess::MemoryWrite };
    }

    access = RemoveUnsupportedAccesses(access, queueType);

    AccessScope scope{ .sync = GetSync(access) };
    // DX12 has no vertex or pixel shading sync which allows for acceleration structure reads.
    if (access & (Access::VertexRead | Access::PixelRead))
        scope.sync = BarrierSync::AllCommands;
    if (access & (Access::AnyShaderRead | Access::BuildRead))
        scope.access |= BarrierAccess::AccelerationStructureRead;
    if (access & Access::BuildWrite)
        scope.access |= BarrierAccess::AccelerationStructureWrite;
    return scope;
}

TextureLayout AccessUtils::GetTextureLayout(Flags<Access> access)
{
    using namespace AccessUtils_Internal;
    ValidateAccess(access, TextureAccesses);

    if (access == Access::Undefined)
        return TextureLayout::Undefined;
    if (access & AnyShaderWrite)
        return TextureLayout::ShaderReadWrite;
    if (access & Access::CopyWrite)
        return TextureLayout::CopyDest;
    if (access & Access::ColorTarget)
        return TextureLayout::RenderTarget;
    if (access & Access::DepthWrite)
        return TextureLayout::DepthStencilWrite;
    if (access & Access::DepthRead)
        return access == Access::DepthRead ? TextureLayout::DepthStencilRead : TextureLayout::DepthStencilGenericRead;
    if (access & Access::CopyRead && access & Access::AnyShaderRead)
        return TextureLayout::GenericRead;
    if (access & (Access::CopyRead | Access::Present))
        return TextureLayout::CopySource;
    return TextureLayout::ShaderRead;
}

} // namespace vex
