#pragma once

#include <unordered_map>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIPipelineState.h>
#include <Vex/RHI/RHIResourceLayout.h>

namespace vex
{

class Graphics;

class PipelineStateCache
{
public:
    PipelineStateCache(NonNullPtr<RHI> rhi, RHIDescriptorPool& descriptorPool);
    ~PipelineStateCache();

    PipelineStateCache(PipelineStateCache&&) = default;
    PipelineStateCache& operator=(PipelineStateCache&&) = default;

    RHIGraphicsPipelineState* GetGraphicsPipelineState(const DrawDesc& drawDesc,
                                                       const RenderTargetState& renderTargetState,
                                                       std::optional<IndexFormat> indexFormat,
                                                       std::vector<std::unique_ptr<RHIObject>>& deferredReleases);
    RHIGraphicsPipelineState* GetGraphicsPipelineState(const DispatchMeshDesc& drawDesc,
                                                       const RenderTargetState& renderTargetState,
                                                       std::vector<std::unique_ptr<RHIObject>>& deferredReleases);
    RHIComputePipelineState* GetComputePipelineState(const ShaderView& computeShader,
                                                     std::vector<std::unique_ptr<RHIObject>>& deferredReleases);
    RHIRayTracingPipelineState* GetRayTracingPipelineState(const RayTracingShaderCollection& shaderCollection,
                                                           RHIAllocator& allocator,
                                                           std::vector<std::unique_ptr<RHIObject>>& deferredReleases,
                                                           RHIRayTracingPipelineState::ShaderTableBuffers& oldBuffers);

    std::unique_ptr<RHIResourceLayout> resourceLayout;

private:
    RHI* rhi;

    std::unordered_map<RHIGraphicsPipelineState::Key,
                       std::unique_ptr<RHIGraphicsPipelineState>,
                       RHIGraphicsPipelineState::Hasher>
        graphicsPSCache;
    std::unordered_map<RHIComputePipelineState::Key, std::unique_ptr<RHIComputePipelineState>> computePSCache;
    std::unordered_map<RayTracingPSOKey, std::unique_ptr<RHIRayTracingPipelineState>> rayTracingPSCache;
};

} // namespace vex