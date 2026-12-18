#include "PipelineStateCache.h"

#include <Vex/Core/RayTracing.h>
#include <Vex/Core/ShaderView.h>
#include <Vex/Framework/Validation.h>
#include <VexMacros.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIBuffer.h>

namespace vex
{

PipelineStateCache::PipelineStateCache(NonNullPtr<RHI> rhi,
                                       RHIDescriptorPool& descriptorPool,
                                       Span<const StaticTextureSampler> staticSamplers)
    : resourceLayout(rhi->CreateResourceLayout(descriptorPool, staticSamplers))
    , rhi(rhi)
{
}

PipelineStateCache::~PipelineStateCache() = default;

RHIGraphicsPipelineState* PipelineStateCache::GetGraphicsPipelineState(const DrawDesc& drawDesc,
                                                                       const RenderTargetState& renderTargetState,
                                                                       std::optional<IndexFormat> indexFormat)
{
    if ((drawDesc.pixelShader && drawDesc.pixelShader->IsErrored()) || drawDesc.vertexShader.IsErrored())
    {
        return nullptr;
    }

    ValidationUtil::ValidateDrawDesc(drawDesc, rhi->GetPhysicalDevice());
    GraphicsPSOKey key{ drawDesc, renderTargetState, indexFormat };
    auto it = graphicsPSCache.find(key);
    if (it == graphicsPSCache.end())
    {
        std::string psName =
            PSOUtil::GetGraphicsPSOName(drawDesc, renderTargetState, graphicsPSCache.hash_function()(key));
        it = graphicsPSCache
                 .emplace(key,
                          rhi->CreateGraphicsPipelineState({ .name = std::move(psName),
                                                             .vertexShader = drawDesc.vertexShader,
                                                             .pixelShader = drawDesc.pixelShader,
                                                             .inputAssembly = drawDesc.inputAssembly,
                                                             .restartIndexFormat = key.restartIndexFormat,
                                                             .rasterizerState = drawDesc.rasterizerState,
                                                             .depthStencilState = drawDesc.depthStencilState,
                                                             .colorBlendState = drawDesc.colorBlendState,
                                                             .renderTargetState = renderTargetState,
                                                             .layout = *resourceLayout }))
                 .first;
    }
    return it->second.get();
}

RHIGraphicsPipelineState* PipelineStateCache::GetGraphicsPipelineState(const DispatchMeshDesc& drawDesc,
                                                                       const RenderTargetState& renderTargetState)
{
    if (drawDesc.meshShader.IsErrored() ||
        (drawDesc.amplificationShader && drawDesc.amplificationShader->IsErrored()) ||
        (drawDesc.pixelShader && drawDesc.pixelShader->IsErrored()))
    {
        return nullptr;
    }

    ValidationUtil::ValidateDispatchMeshDesc(drawDesc, rhi->GetPhysicalDevice());
    GraphicsPSOKey key{ drawDesc, renderTargetState };
    auto it = graphicsPSCache.find(key);
    if (it == graphicsPSCache.end())
    {
        std::string psName =
            PSOUtil::GetGraphicsPSOName(drawDesc, renderTargetState, graphicsPSCache.hash_function()(key));
        it = graphicsPSCache
                 .emplace(key,
                          rhi->CreateGraphicsPipelineState({ .name = std::move(psName),
                                                             .meshShader = drawDesc.meshShader,
                                                             .amplificationShader = drawDesc.amplificationShader,
                                                             .pixelShader = drawDesc.pixelShader,
                                                             .inputAssembly = drawDesc.inputAssembly,
                                                             .rasterizerState = drawDesc.rasterizerState,
                                                             .depthStencilState = drawDesc.depthStencilState,
                                                             .colorBlendState = drawDesc.colorBlendState,
                                                             .renderTargetState = renderTargetState,
                                                             .layout = *resourceLayout }))
                 .first;
    }
    return it->second.get();
}

RHIComputePipelineState* PipelineStateCache::GetComputePipelineState(const ShaderView& computeShader)
{
    if (computeShader.IsErrored())
    {
        return nullptr;
    }

    ValidationUtil::ValidateComputeShader(computeShader);
    ComputePSOKey key{ computeShader };
    auto it = computePSCache.find(key);
    if (it == computePSCache.end())
    {
        std::string psName = PSOUtil::GetComputePSOName(computeShader, computePSCache.hash_function()(key));
        it = computePSCache
                 .emplace(key,
                          rhi->CreateComputePipelineState(
                              { .name = std::move(psName), .computeShader = computeShader, .layout = *resourceLayout }))
                 .first;
    }
    return it->second.get();
}

RHIRayTracingPipelineState* PipelineStateCache::GetRayTracingPipelineState(
    const RayTracingShaderCollection& shaderCollection, RHIAllocator& allocator)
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

    ValidationUtil::ValidateRayTracingShaderCollection(shaderCollection);
    RayTracingPSOKey key{ shaderCollection };
    auto it = rayTracingPSCache.find(key);
    if (it == rayTracingPSCache.end())
    {
        std::string psName = PSOUtil::GetRayTracingPSOName(shaderCollection, rayTracingPSCache.hash_function()(key));
        it = rayTracingPSCache
                 .emplace(key,
                          rhi->CreateRayTracingPipelineState({ .name = std::move(psName),
                                                               .shaderCollection = shaderCollection,
                                                               .layout = *resourceLayout,
                                                               .allocator = allocator }))
                 .first;
    }

    return it->second.get();
}

} // namespace vex