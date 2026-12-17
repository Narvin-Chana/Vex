#pragma once

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHICommandList.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

class DX12CommandList final : public RHICommandListBase
{
public:
    DX12CommandList(NonNullPtr<DX12GPUContext> ctx, QueueType type);

    virtual void Open() override;
    virtual void Close() override;

    virtual void SetViewport(
        float x, float y, float width, float height, float minDepth = 0.0f, float maxDepth = 1.0f) override;
    virtual void SetScissor(i32 x, i32 y, u32 width, u32 height) override;

    virtual void SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState) override;
    virtual void SetPipelineState(const RHIComputePipelineState& computePipelineState) override;
    virtual void SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState) override;
    virtual void InvalidatePipelineState() override;

    virtual void SetLayout(CommandListBindPoint bindPoint, RHIResourceLayout& layout) override;
    virtual void SetConstants(CommandListBindPoint bindPoint, Span<const byte> constants) override;
    virtual void SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& resourceLayout) override;
    virtual void SetInputAssembly(InputAssembly inputAssembly) override;
    virtual void SetBlendConstants(std::array<float, 4> colorBlendConstants) override;
    virtual void SetStencilReference(u8 frontStencilReference, u8 backStencilReference) override;
    virtual void SetDepthBounds(float minDepthBounds, float maxDepthBounds) override;

    virtual RHITextureState GetClearTextureBarrierState(const TextureDesc& desc,
                                                        Span<const TextureClearRect> clearRects) override;
    virtual void ClearTexture(RHITexture& texture,
                              const TextureSubresource& subresource,
                              TextureUsage usage,
                              const TextureClearValue& clearValue,
                              Span<const TextureClearRect> clearRects) override;

    virtual void EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                              Span<const RHITextureBarrier> textureBarriers,
                              Span<const GlobalBarrier> globalBarriers) override;

    virtual void BeginRendering(const RHIDrawResources& resources) override;
    virtual void EndRendering() override;

    virtual void Draw(u32 vertexCount, u32 instanceCount = 1, u32 vertexOffset = 0, u32 instanceOffset = 0) override;
    virtual void DrawIndexed(
        u32 indexCount, u32 instanceCount, u32 indexOffset, i32 vertexOffset, u32 instanceOffset) override;

    virtual void SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers) override;
    virtual void SetIndexBuffer(const RHIIndexBufferView& indexBuffer) override;

    virtual void Dispatch(const std::array<u32, 3>& groupCount) override;
    virtual void DispatchMesh(const std::array<u32, 3>& groupCount) override;

    virtual void TraceRays(const TraceRaysDesc& rayTracingArgs,
                           const RHIRayTracingPipelineState& rayTracingPipelineState) override;

    virtual void GenerateMips(RHITexture& texture, const TextureSubresource& subresource) override;

    using RHICommandListBase::Copy;
    virtual void Copy(RHITexture& src, RHITexture& dst) override;
    virtual void Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescs) override;
    virtual void Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription) override;
    virtual void Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescriptions) override;
    virtual void Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescriptions) override;

    virtual QueryHandle BeginTimestampQuery() override;
    virtual void EndTimestampQuery(QueryHandle handle) override;
    virtual void ResolveTimestampQueries(u32 firstQuery, u32 queryCount) override;

    virtual void BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer) override;
    virtual void BuildTLAS(RHIAccelerationStructure& as,
                           RHIBuffer& scratchBuffer,
                           RHIBuffer& uploadBuffer,
                           const RHITLASBuildDesc& desc) override;

    ComPtr<ID3D12GraphicsCommandList10>& GetNativeCommandList()
    {
        return commandList;
    }

    RHIScopedGPUEvent CreateScopedMarker(const char* label, std::array<float, 3> labelColor) override;

private:
    NonNullPtr<DX12GPUContext> ctx;
    bool emitGPUScopedEvents = false;
    ComPtr<ID3D12GraphicsCommandList10> commandList;

    // Underlying memory of the command list.
    ComPtr<ID3D12CommandAllocator> commandAllocator;

    // DX12 command lists have a single pipeline state slot shared by graphics, compute and ray tracing pipelines.
    ID3D12DeviceChild* boundPipelineState = nullptr;

    // Avoid re-allocating vectors on each barrier emit, instead we keep vectors here and clear/reserve.
    std::vector<D3D12_BUFFER_BARRIER> scratchBufferBarriers;
    std::vector<D3D12_TEXTURE_BARRIER> scratchTextureBarriers;
    std::vector<D3D12_BARRIER_GROUP> scratchBarrierGroups;
};

} // namespace vex::dx12