#pragma once

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/RayTracing.h>
#include <Vex/Core/ShaderView.h>
#include <Vex/Core/Types.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

struct RHIComputePipelineDesc
{
    std::string name;
    ShaderView computeShader;
    RHIResourceLayout& layout;
};

struct RHIGraphicsPipelineDesc
{
    std::string name;
    // Exactly one of vertexShader and meshShader must be set.
    std::optional<ShaderView> vertexShader;
    std::optional<ShaderView> meshShader;
    std::optional<ShaderView> amplificationShader;
    std::optional<ShaderView> pixelShader;
    InputAssembly inputAssembly;
    IndexFormat restartIndexFormat = IndexFormat::U32;
    RasterizerState rasterizerState;
    DepthStencilState depthStencilState;
    ColorBlendState colorBlendState;
    RenderTargetState renderTargetState;
    RHIResourceLayout& layout;
};

class RHIGraphicsPipelineState : public RHIObject
{
public:
    RHIGraphicsPipelineState(const RHIGraphicsPipelineState&) = delete;
    RHIGraphicsPipelineState& operator=(const RHIGraphicsPipelineState&) = delete;
    RHIGraphicsPipelineState(RHIGraphicsPipelineState&&) = delete;
    RHIGraphicsPipelineState& operator=(RHIGraphicsPipelineState&&) = delete;

protected:
    RHIGraphicsPipelineState() = default;
};

class RHIComputePipelineState : public RHIObject
{
public:
    RHIComputePipelineState(const RHIComputePipelineState&) = delete;
    RHIComputePipelineState& operator=(const RHIComputePipelineState&) = delete;
    RHIComputePipelineState(RHIComputePipelineState&&) = delete;
    RHIComputePipelineState& operator=(RHIComputePipelineState&&) = delete;

protected:
    RHIComputePipelineState() = default;
};

struct RHIRayTracingPipelineDesc
{
    std::string name;
    const RayTracingShaderCollection& shaderCollection;
    RHIResourceLayout& layout;
    RHIAllocator& allocator;
};

class RHIRayTracingPipelineState : public RHIObject
{
public:
    RHIRayTracingPipelineState(const RHIRayTracingPipelineState&) = delete;
    RHIRayTracingPipelineState& operator=(const RHIRayTracingPipelineState&) = delete;
    RHIRayTracingPipelineState(RHIRayTracingPipelineState&&) = delete;
    RHIRayTracingPipelineState& operator=(RHIRayTracingPipelineState&&) = delete;

protected:
    RHIRayTracingPipelineState() = default;
};

} // namespace vex
