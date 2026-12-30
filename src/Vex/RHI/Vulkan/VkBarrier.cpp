#include "VkBarrier.h"

namespace vex::vk
{

::vk::PipelineStageFlags2 BarrierSyncToVulkan(Flags<BarrierSync> barrierSync)
{
    using enum BarrierSync;
    using enum ::vk::PipelineStageFlagBits2;

    ::vk::PipelineStageFlags2 stages;
    if (barrierSync & IndexInput)
        stages |= eIndexInput;
    if (barrierSync & VertexShader)
        stages |= ePreRasterizationShaders;
    if (barrierSync & PixelShader)
        stages |= eFragmentShader;
    if (barrierSync & DepthStencil)
        stages |= eEarlyFragmentTests | eLateFragmentTests;
    if (barrierSync & ComputeShader)
        stages |= eComputeShader;
    if (barrierSync & Copy)
        stages |= eTransfer;
    if (barrierSync & RenderTarget)
        stages |= eColorAttachmentOutput;
    if (barrierSync & DrawIndirect)
        stages |= eDrawIndirect;
    if (barrierSync & RayTracing)
        stages |= eRayTracingShaderKHR;
    if (barrierSync & BuildAccelerationStructure)
        stages |= eAccelerationStructureBuildKHR;
    if (barrierSync & AllCommands)
        stages |= eAllCommands;
    return stages;
}

::vk::AccessFlags2 BarrierAccessToVulkan(Flags<BarrierAccess> barrierAccess)
{
    using enum BarrierAccess;
    using enum ::vk::AccessFlagBits2;

    ::vk::AccessFlags2 access;
    if (barrierAccess & IndirectCommandRead)
        access |= eIndirectCommandRead;
    if (barrierAccess & IndexRead)
        access |= eIndexRead;
    if (barrierAccess & UniformRead)
        access |= eUniformRead;
    if (barrierAccess & ShaderRead)
        access |= eShaderRead;
    if (barrierAccess & ShaderReadWrite)
        access |= eShaderRead | eShaderWrite;
    if (barrierAccess & RenderTarget)
        access |= eColorAttachmentRead | eColorAttachmentWrite;
    if (barrierAccess & DepthStencilRead)
        access |= eDepthStencilAttachmentRead;
    if (barrierAccess & DepthStencilWrite)
        access |= eDepthStencilAttachmentWrite;
    if (barrierAccess & CopySource)
        access |= eTransferRead;
    if (barrierAccess & CopyDest)
        access |= eTransferWrite;
    if (barrierAccess & AccelerationStructureRead)
        access |= eAccelerationStructureReadKHR;
    if (barrierAccess & AccelerationStructureWrite)
        access |= eAccelerationStructureWriteKHR;
    if (barrierAccess & MemoryWrite)
        access |= eMemoryWrite;
    return access;
}

::vk::ImageLayout TextureLayoutToVulkan(TextureLayout textureLayout)
{
    using enum TextureLayout;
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