#pragma once

#include <unordered_map>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/TextureSampler.h>

#include <Vex/RHI/PipelineState.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIPipelineState.h>
#include <Vex/RHI/RHIResourceLayout.h>

namespace vex
{


class PipelineStateCache
{
public:
    PipelineStateCache(NonNullPtr<RHI> rhi,
                       RHIDescriptorPool& descriptorPool,
                       Span<const StaticTextureSampler> staticSamplers);
    ~PipelineStateCache();

    PipelineStateCache(PipelineStateCache&&) = default;
    PipelineStateCache& operator=(PipelineStateCache&&) = default;

    RHIGraphicsPipelineState* GetGraphicsPipelineState(const DrawDesc& drawDesc,
                                                       const RenderTargetState& renderTargetState,
                                                       std::optional<IndexFormat> indexFormat);
    RHIGraphicsPipelineState* GetGraphicsPipelineState(const DispatchMeshDesc& drawDesc,
                                                       const RenderTargetState& renderTargetState);
    RHIComputePipelineState* GetComputePipelineState(const ShaderView& computeShader);
    RHIRayTracingPipelineState* GetRayTracingPipelineState(const RayTracingShaderCollection& shaderCollection,
                                                           RHIAllocator& allocator);

    std::unique_ptr<RHIResourceLayout> resourceLayout;

private:
    RHI* rhi;

    std::unordered_map<RHIGraphicsPipelineState::Key,
                       std::unique_ptr<RHIGraphicsPipelineState>,
                       RHIGraphicsPipelineState::Hasher>
        graphicsPSCache;
    std::unordered_map<ComputePSOKey, std::unique_ptr<RHIComputePipelineState>> computePSCache;
    std::unordered_map<RayTracingPSOKey, std::unique_ptr<RHIRayTracingPipelineState>> rayTracingPSCache;
};

} // namespace vex