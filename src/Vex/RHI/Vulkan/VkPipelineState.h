#pragma once

#include <Vex/Core/Utility/MaybeUninitialized.h>

#include <Vex/RHI/RHIPipelineState.h>

#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkShaderTable.h>

namespace vex::vk
{

class VkGraphicsPipelineState final : public RHIGraphicsPipelineStateBase
{
public:
    using Hasher = decltype([](const Key& key) -> std::size_t
    {
        // TODO(https://trello.com/c/2KeJ2cXy): Determine which keys are not needed in Vulkan. 
        // I'll let @alexandreLBarrett handle this since you implemented the Vk graphics code.
        std::size_t seed = 0;
        VEX_HASH_COMBINE(seed, key.vertexShader);
        VEX_HASH_COMBINE(seed, key.pixelShader);
        VEX_HASH_COMBINE(seed, key.meshShader);
        VEX_HASH_COMBINE(seed, key.amplificationShader);
        // Input assembly is bound dynamically.
        VEX_HASH_COMBINE(seed, key.rasterizerState);
        VEX_HASH_COMBINE(seed, key.depthStencilState);
        VEX_HASH_COMBINE(seed, key.colorBlendState);
        VEX_HASH_COMBINE(seed, key.renderTargetState);
        return seed;
    });

    VkGraphicsPipelineState(std::string name,
                            const Key& key,
                            NonNullPtr<VkGPUContext> ctx,
                            ::vk::PipelineCache psoCache);
    VkGraphicsPipelineState(VkGraphicsPipelineState&&) = default;
    VkGraphicsPipelineState& operator=(VkGraphicsPipelineState&&) = default;
    virtual void Compile(const ShaderView& vertexShader,
                         const ShaderView* pixelShader,
                         RHIResourceLayout& resourceLayout) override;

    virtual void Compile(const ShaderView& meshShader,
                         const ShaderView* amplificationShader,
                         const ShaderView* pixelShader,
                         RHIResourceLayout& resourceLayout) override;

    virtual void Cleanup(std::vector<RHIDeferredRelease>& deferredReleases) override;

    void CreateGraphicsPipeline(RHIResourceLayout& resourceLayout,
                                std::span<const ::vk::PipelineShaderStageCreateInfo> stages,
                                std::span<const ::vk::DynamicState> dynamicStates);

    ::vk::UniquePipeline graphicsPipeline;

private:
    NonNullPtr<VkGPUContext> ctx;
    ::vk::PipelineCache psoCache;
};

class VkComputePipelineState final : public RHIComputePipelineStateBase
{
public:
    VkComputePipelineState(std::string name,
                           const Key& key,
                           NonNullPtr<VkGPUContext> ctx,
                           ::vk::PipelineCache psoCache);
    VkComputePipelineState(VkComputePipelineState&&) = default;
    VkComputePipelineState& operator=(VkComputePipelineState&&) = default;
    virtual void Compile(const ShaderView& computeShader, RHIResourceLayout& resourceLayout) override;
    virtual void Cleanup(std::vector<RHIDeferredRelease>& deferredReleases) override;

    ::vk::UniquePipeline computePipeline;

private:
    NonNullPtr<VkGPUContext> ctx;
    ::vk::PipelineCache psoCache;
};

class VkRayTracingPipelineState final : public RHIRayTracingPipelineStateBase
{
public:
    VkRayTracingPipelineState(std::string name,
                              const Key& key,
                              NonNullPtr<VkGPUContext> ctx,
                              ::vk::PipelineCache psoCache);
    VkRayTracingPipelineState(VkRayTracingPipelineState&&) = default;
    VkRayTracingPipelineState& operator=(VkRayTracingPipelineState&&) = default;
    virtual ShaderTableBuffers Compile(const RayTracingShaderCollection& shaderCollection,
                                       RHIResourceLayout& resourceLayout,
                                       RHIAllocator& allocator) override;
    virtual void Cleanup(std::vector<RHIDeferredRelease>& deferredReleases) override;

    ::vk::UniquePipeline rtPipeline;

    MaybeUninitialized<VkShaderTable> rayGenTable;
    MaybeUninitialized<VkShaderTable> rayMissTable;
    MaybeUninitialized<VkShaderTable> groupHitTable;
    MaybeUninitialized<VkShaderTable> rayCallableTable;

private:
    NonNullPtr<VkGPUContext> ctx;
    ::vk::PipelineCache psoCache;
};

} // namespace vex::vk