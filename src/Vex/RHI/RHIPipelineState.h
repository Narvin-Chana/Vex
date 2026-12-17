#pragma once

#include <memory>
#include <utility>
#include <vector>

#include <Vex/Core/Containers/InlineVector.h>
#include <Vex/Core/ShaderView.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/MaybeUninitialized.h>

#include <Vex/RHI/PipelineState.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHIGraphicsPipelineState : public RHIObject
{
public:
    using Key = GraphicsPSOKey;

    struct Hasher
    {
        std::size_t operator()(const Key& key) const;
    };

    RHIGraphicsPipelineState(const RHIGraphicsPipelineState&) = delete;
    RHIGraphicsPipelineState& operator=(const RHIGraphicsPipelineState&) = delete;
    RHIGraphicsPipelineState(RHIGraphicsPipelineState&&) = delete;
    RHIGraphicsPipelineState& operator=(RHIGraphicsPipelineState&&) = delete;

    void Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases);

    void Compile(const ShaderView& vertexShader, const ShaderView* pixelShader, RHIResourceLayout& resourceLayout);

    void Compile(const ShaderView& meshShader,
                 const ShaderView* amplificationShader,
                 const ShaderView* pixelShader,
                 RHIResourceLayout& resourceLayout);

    std::string name;
    Key key;
    u32 rootSignatureVersion = 0;

protected:
    explicit RHIGraphicsPipelineState(std::string name, Key key)
        : name{ std::move(name) }
        , key{ std::move(key) }
    {
    }
};

class RHIComputePipelineState : public RHIObject
{
public:
    using Key = ComputePSOKey;

    RHIComputePipelineState(const RHIComputePipelineState&) = delete;
    RHIComputePipelineState& operator=(const RHIComputePipelineState&) = delete;
    RHIComputePipelineState(RHIComputePipelineState&&) = delete;
    RHIComputePipelineState& operator=(RHIComputePipelineState&&) = delete;
    void Compile(const ShaderView& computeShader, RHIResourceLayout& resourceLayout);
    void Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases);

    std::string name;
    Key key;
    u32 rootSignatureVersion = 0;

protected:
    explicit RHIComputePipelineState(std::string name, Key key)
        : name{ std::move(name) }
        , key{ std::move(key) }
    {
    }
};

class RHIRayTracingPipelineState : public RHIObject
{
public:
    using Key = RayTracingPSOKey;
    // One buffer per shader table type: ray generation, miss, hit group and callable.
    using ShaderTableBuffers = InlineVector<std::unique_ptr<RHIBuffer>, 4>;

    RHIRayTracingPipelineState(const RHIRayTracingPipelineState&) = delete;
    RHIRayTracingPipelineState& operator=(const RHIRayTracingPipelineState&) = delete;
    RHIRayTracingPipelineState(RHIRayTracingPipelineState&&) = delete;
    RHIRayTracingPipelineState& operator=(RHIRayTracingPipelineState&&) = delete;
    ShaderTableBuffers Compile(const RayTracingShaderCollection& shaderCollection,
                               RHIResourceLayout& resourceLayout,
                               RHIAllocator& allocator);
    void Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases);

    std::string name;
    Key key;
    u32 rootSignatureVersion = 0;

protected:
    explicit RHIRayTracingPipelineState(std::string name, Key key)
        : name{ std::move(name) }
        , key{ std::move(key) }
    {
    }
};

} // namespace vex
