#pragma once

#include <Vex/Core/Utility/MaybeUninitialized.h>

#include <Vex/RHI/RHIPipelineState.h>

#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkShaderTable.h>

namespace vex::vk
{
class VkGraphicsPipelineState final : public RHIGraphicsPipelineState
{
public:
    VkGraphicsPipelineState(std::string name,
                            const Key& key,
                            NonNullPtr<VkGPUContext> ctx,
                            ::vk::PipelineCache psoCache);

    void CreateGraphicsPipeline(RHIResourceLayout& resourceLayout,
                                std::span<const ::vk::PipelineShaderStageCreateInfo> stages,
                                std::span<const ::vk::DynamicState> dynamicStates);

    ::vk::UniquePipeline graphicsPipeline;

    NonNullPtr<VkGPUContext> ctx;
    ::vk::PipelineCache psoCache;
};

class VkComputePipelineState final : public RHIComputePipelineState
{
public:
    VkComputePipelineState(std::string name,
                           const Key& key,
                           NonNullPtr<VkGPUContext> ctx,
                           ::vk::PipelineCache psoCache);

    ::vk::UniquePipeline computePipeline;

    NonNullPtr<VkGPUContext> ctx;
    ::vk::PipelineCache psoCache;
};

class VkRayTracingPipelineState final : public RHIRayTracingPipelineState
{
public:
    VkRayTracingPipelineState(std::string name,
                              const Key& key,
                              NonNullPtr<VkGPUContext> ctx,
                              ::vk::PipelineCache psoCache);

    ::vk::UniquePipeline rtPipeline;

    MaybeUninitialized<VkShaderTable> rayGenTable;
    MaybeUninitialized<VkShaderTable> rayMissTable;
    MaybeUninitialized<VkShaderTable> groupHitTable;
    MaybeUninitialized<VkShaderTable> rayCallableTable;

    NonNullPtr<VkGPUContext> ctx;
    ::vk::PipelineCache psoCache;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIGraphicsPipelineState>
{
    using Type = vk::VkGraphicsPipelineState;
};

template <>
struct vex::RHIImplType<vex::RHIComputePipelineState>
{
    using Type = vk::VkComputePipelineState;
};

template <>
struct vex::RHIImplType<vex::RHIRayTracingPipelineState>
{
    using Type = vk::VkRayTracingPipelineState;
};
