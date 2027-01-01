#pragma once

#include <unordered_map>

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Framework/PipelineStateKey.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIPipelineState.h>

namespace vex
{


class PipelineStateCache
{
public:
    explicit PipelineStateCache(NonNullPtr<RHI> rhi);
    ~PipelineStateCache();

    PipelineStateCache(PipelineStateCache&&) = default;
    PipelineStateCache& operator=(PipelineStateCache&&) = default;

    RHIGraphicsPipelineState* GetGraphicsPipelineState(const DrawDesc& drawDesc,
                                                       const RenderTargetState& renderTargetState,
                                                       std::optional<IndexFormat> indexFormat);
    RHIGraphicsPipelineState* GetGraphicsPipelineState(const DispatchMeshDesc& drawDesc,
                                                       const RenderTargetState& renderTargetState);
    RHIComputePipelineState* GetComputePipelineState(const ShaderView& computeShader);
    RHIRayTracingPipelineState* GetRayTracingPipelineState(const RayTracingShaderCollection& shaderCollection);

private:
    RHI* rhi;

    std::unordered_map<GraphicsPSOKey, std::unique_ptr<RHIGraphicsPipelineState>> graphicsPSCache;
    std::unordered_map<ComputePSOKey, std::unique_ptr<RHIComputePipelineState>> computePSCache;
    std::unordered_map<RayTracingPSOKey, std::unique_ptr<RHIRayTracingPipelineState>> rayTracingPSCache;
};

} // namespace vex