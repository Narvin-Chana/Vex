#include "VkBarrier.h"

#include <utility>

#include <Vex/Core/Logger.h>

namespace vex::vk
{

::vk::PipelineStageFlags2 RHIBarrierSyncToVulkan(RHIBarrierSync barrierSync)
{
    using enum RHIBarrierSync;
    using enum ::vk::PipelineStageFlagBits2;

    switch (barrierSync)
    {
    case None:
        return eNone;
    case VertexInput:
        return eVertexInput;
    case VertexShader:
        return eVertexShader;
    case TessellationControl:
        return eTessellationControlShader;
    case TessellationEvaluation:
        return eTessellationEvaluationShader;
    case GeometryShader:
        return eGeometryShader;
    case PixelShader:
        return eFragmentShader;
    case EarlyFragment:
        return eEarlyFragmentTests;
    case LateFragment:
        return eLateFragmentTests;
    case DepthStencil:
        return eFragmentShader | eEarlyFragmentTests | eLateFragmentTests;
    case ComputeShader:
        return eComputeShader;
    case Copy:
        return eTransfer;
    case RenderTarget:
        return eColorAttachmentOutput;
    case DrawIndirect:
        return eDrawIndirect;
    case RayTracing:
        return eRayTracingShaderKHR;
    case BuildAccelerationStructure:
        return eAccelerationStructureBuildKHR;
    case AllGraphics:
        return eAllGraphics;
    case AllCommands:
        return eAllCommands;
    case Blit:
        return eBlit;
    case Clear:
        return eClear;
    default:
        VEX_LOG(Fatal, "Unsupported RHIBarrierSync!");
        std::unreachable();
    }
}

::vk::AccessFlags2 RHIBarrierAccessToVulkan(RHIBarrierAccess barrierAccess)
{
    using enum RHIBarrierAccess;
    using enum ::vk::AccessFlagBits2;

    switch (barrierAccess)
    {
    case NoAccess:
        return eNone;
    case IndirectCommandRead:
        return eIndirectCommandRead;
    case VertexInputRead:
        return eVertexAttributeRead | eIndexRead;
    case UniformRead:
        return eUniformRead;
    case ShaderRead:
        return eShaderRead;
    case ShaderReadWrite:
        return eShaderRead | eShaderWrite;
    case RenderTarget:
        return eColorAttachmentRead | eColorAttachmentWrite;
    case DepthStencilRead:
        return eDepthStencilAttachmentRead;
    case DepthStencilWrite:
        return eDepthStencilAttachmentWrite;
    case DepthStencilReadWrite:
        return eDepthStencilAttachmentRead | eDepthStencilAttachmentWrite;
    case CopySource:
        return eTransferRead;
    case CopyDest:
        return eTransferWrite;
    case AccelerationStructureRead:
        return eAccelerationStructureReadKHR;
    case AccelerationStructureWrite:
        return eAccelerationStructureWriteKHR;
    case MemoryRead:
        return eMemoryRead;
    case MemoryWrite:
        return eMemoryWrite;
    default:
        VEX_LOG(Fatal, "Unsupported RHIBarrierAccess type.");
        std::unreachable();
    }
}

::vk::ImageLayout RHITextureLayoutToVulkan(RHITextureLayout textureLayout)
{
    using enum RHITextureLayout;
    using enum ::vk::ImageLayout;

    switch (textureLayout)
    {
    case Undefined:
        return eUndefined;
    case Present:
        return ePresentSrcKHR;
    default:
        // With UnifiedImageLayouts we can use general *almost* everywhere.
        return eGeneral;
    }
}

} // namespace vex::vk