#include "PipelineStateCache.h"

#include <VexMacros.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RayTracing.h>
#include <Vex/RHI/ShaderView.h>

namespace vex
{

PipelineStateCache::PipelineStateCache(NonNullPtr<RHI> rhi, RHIDescriptorPool& descriptorPool)
    : resourceLayout(rhi->CreateResourceLayout(descriptorPool))
    , rhi(rhi)
{
}

PipelineStateCache::~PipelineStateCache() = default;

RHIGraphicsPipelineState* PipelineStateCache::GetGraphicsPipelineState(
    const DrawDesc& drawDesc,
    const RenderTargetState& renderTargetState,
    std::optional<IndexFormat> indexFormat,
    std::vector<RHIDeferredRelease>& deferredReleases)
{
    if ((drawDesc.pixelShader && drawDesc.pixelShader->IsErrored()) || drawDesc.vertexShader.IsErrored())
    {
        return nullptr;
    }

    GraphicsPSOKey key{ drawDesc, renderTargetState, indexFormat, rhi->GetPhysicalDevice() };
    auto it = graphicsPSCache.find(key);
    if (it == graphicsPSCache.end())
    {
        std::string psName =
            PSOUtil::GetGraphicsPSOName(drawDesc, renderTargetState, graphicsPSCache.hash_function()(key));
        it = graphicsPSCache.emplace(key, rhi->CreateGraphicsPipelineState(std::move(psName), key)).first;
    }
    RHIGraphicsPipelineState& ps = it->second;

    bool pipelineStateStale = false;
    pipelineStateStale |= resourceLayout->version > ps.rootSignatureVersion;
    if (pipelineStateStale)
    {
        // Avoid PSO being destroyed while frame is in flight.
        ps.Cleanup(deferredReleases);
        ps.Compile(drawDesc.vertexShader, drawDesc.pixelShader ? &*drawDesc.pixelShader : nullptr, *resourceLayout);
    }

    return &ps;
}

RHIGraphicsPipelineState* PipelineStateCache::GetGraphicsPipelineState(
    const DispatchMeshDesc& drawDesc,
    const RenderTargetState& renderTargetState,
    std::vector<RHIDeferredRelease>& deferredReleases)
{
    if (drawDesc.meshShader.IsErrored() ||
        (drawDesc.amplificationShader && drawDesc.amplificationShader->IsErrored()) ||
        (drawDesc.pixelShader && drawDesc.pixelShader->IsErrored()))
    {
        return nullptr;
    }

    GraphicsPSOKey key{ drawDesc, renderTargetState, rhi->GetPhysicalDevice() };
    auto it = graphicsPSCache.find(key);
    if (it == graphicsPSCache.end())
    {
        std::string psName =
            PSOUtil::GetGraphicsPSOName(drawDesc, renderTargetState, graphicsPSCache.hash_function()(key));
        it = graphicsPSCache.emplace(key, rhi->CreateGraphicsPipelineState(std::move(psName), key)).first;
    }
    RHIGraphicsPipelineState& ps = it->second;

    bool pipelineStateStale = false;
    pipelineStateStale |= resourceLayout->version > ps.rootSignatureVersion;
    if (pipelineStateStale)
    {
        // Avoid PSO being destroyed while frame is in flight.
        ps.Cleanup(deferredReleases);
        ps.Compile(drawDesc.meshShader,
                   drawDesc.amplificationShader ? &*drawDesc.amplificationShader : nullptr,
                   drawDesc.pixelShader ? &*drawDesc.pixelShader : nullptr,
                   *resourceLayout);
    }

    return &ps;
}

RHIComputePipelineState* PipelineStateCache::GetComputePipelineState(const ShaderView& computeShader,
                                                                     std::vector<RHIDeferredRelease>& deferredReleases)
{
    if (computeShader.IsErrored())
    {
        return nullptr;
    }

    ComputePSOKey key{ computeShader };
    auto it = computePSCache.find(key);
    if (it == computePSCache.end())
    {
        std::string psName = PSOUtil::GetComputePSOName(computeShader, computePSCache.hash_function()(key));
        it = computePSCache.emplace(key, rhi->CreateComputePipelineState(std::move(psName), key)).first;
    }
    RHIComputePipelineState& ps = it->second;

    // Recompile PSO if any associated data has changed.
    bool pipelineStateStale = false;
    pipelineStateStale |= resourceLayout->version > ps.rootSignatureVersion;
    if (pipelineStateStale)
    {
        // Avoids PSO being destroyed while frame is in flight.
        ps.Cleanup(deferredReleases);
        ps.Compile(computeShader, *resourceLayout);
    }

    return &ps;
}

RHIRayTracingPipelineState* PipelineStateCache::GetRayTracingPipelineState(
    const RayTracingShaderCollection& shaderCollection,
    RHIAllocator& allocator,
    std::vector<RHIDeferredRelease>& deferredReleases,
    RHIRayTracingPipelineState::ShaderTableBuffers& oldBuffers)
{
    if (std::ranges::any_of(shaderCollection.rayGenerationShaders,
                            [](const ShaderView& view) { return view.IsErrored(); }) ||
        std::ranges::any_of(shaderCollection.rayMissShaders, [](const ShaderView& view) { return view.IsErrored(); }) ||
        std::ranges::any_of(shaderCollection.hitGroups,
                            [](const HitGroup& hg)
                            {
                                if (hg.rayIntersectionShader && hg.rayIntersectionShader->IsErrored())
                                    return true;
                                if (hg.rayAnyHitShader && hg.rayAnyHitShader->IsErrored())
                                    return true;
                                return hg.rayClosestHitShader.IsErrored();
                            }) ||
        std::ranges::any_of(shaderCollection.rayCallableShaders,
                            [](const ShaderView& view) { return view.IsErrored(); }))
    {
        return nullptr;
    }

    RayTracingPSOKey key{ shaderCollection };
    auto it = rayTracingPSCache.find(key);
    if (it == rayTracingPSCache.end())
    {
        std::string psName = PSOUtil::GetRayTracingPSOName(shaderCollection, rayTracingPSCache.hash_function()(key));
        it = rayTracingPSCache.emplace(key, rhi->CreateRayTracingPipelineState(std::move(psName), key)).first;
    }

    RHIRayTracingPipelineState& ps = it->second;
    // Recompile PSO if any associated data has changed.
    bool pipelineStateStale = false;
    pipelineStateStale |= resourceLayout->version > ps.rootSignatureVersion;
    if (pipelineStateStale)
    {
        // Avoids PSO being destroyed while frame is in flight.
        ps.Cleanup(deferredReleases);
        oldBuffers = ps.Compile(shaderCollection, *resourceLayout, allocator);
    }

    return &ps;
}

} // namespace vex