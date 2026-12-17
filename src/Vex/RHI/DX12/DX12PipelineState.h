#pragma once

#include <vector>

#include <Vex/Core/RayTracing.h>
#include <Vex/Core/Utility/Hash.h>
#include <Vex/Core/Utility/MaybeUninitialized.h>

#include <Vex/RHI/RHIPipelineState.h>

#include <Vex/RHI/DX12/DX12Headers.h>
#include <Vex/RHI/DX12/DX12ShaderTable.h>

namespace vex::dx12
{
struct DX12GPUContext;

class DX12GraphicsPipelineState final : public RHIGraphicsPipelineState
{
public:
    DX12GraphicsPipelineState(NonNullPtr<DX12GPUContext> ctx, std::string name, const Key& key);

    ComPtr<ID3D12PipelineState> graphicsPSO;

    CD3DX12_PIPELINE_STATE_STREAM6 CreatePipelineStateStream(const RHIResourceLayout& resourceLayout) const;
    void CreatePipelineState(CD3DX12_PIPELINE_STATE_STREAM6& stream, const RHIResourceLayout& resourceLayout);

    NonNullPtr<DX12GPUContext> ctx;
};

class DX12ComputePipelineState final : public RHIComputePipelineState
{
public:
    DX12ComputePipelineState(NonNullPtr<DX12GPUContext> ctx, std::string name, const Key& key);

    ComPtr<ID3D12PipelineState> computePSO;

    NonNullPtr<DX12GPUContext> ctx;
};

class DX12RayTracingPipelineState final : public RHIRayTracingPipelineState
{
public:
    DX12RayTracingPipelineState(NonNullPtr<DX12GPUContext> ctx, std::string name, const Key& key);

    void PrepareDispatchRays(D3D12_DISPATCH_RAYS_DESC& dispatchRaysDesc, const TraceRaysDesc& rayTracingArgs) const;

    ComPtr<ID3D12StateObject> stateObject;

    void GenerateIdentifiers(const RayTracingShaderCollection& shaderCollection);
    ShaderTableBuffers CreateShaderTables(RHIAllocator& allocator);

    NonNullPtr<DX12GPUContext> ctx;

    std::vector<void*> rayGenerationIdentifiers;
    std::vector<void*> rayMissIdentifiers;
    std::vector<void*> hitGroupIdentifiers;
    std::vector<void*> rayCallableIdentifiers;

    MaybeUninitialized<DX12ShaderTable> rayGenerationShaderTable;
    MaybeUninitialized<DX12ShaderTable> rayMissShaderTable;
    MaybeUninitialized<DX12ShaderTable> hitGroupShaderTable;
    MaybeUninitialized<DX12ShaderTable> rayCallableShaderTable;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIGraphicsPipelineState>
{
    using Type = dx12::DX12GraphicsPipelineState;
};

template <>
struct vex::RHIImplType<vex::RHIComputePipelineState>
{
    using Type = dx12::DX12ComputePipelineState;
};

template <>
struct vex::RHIImplType<vex::RHIRayTracingPipelineState>
{
    using Type = dx12::DX12RayTracingPipelineState;
};
