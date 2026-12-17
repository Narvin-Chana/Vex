#pragma once

#include <array>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/ResourceCopy.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHITexture.h>
#include <Vex/RHI/RHITimestampQueryPool.h>

namespace vex
{

struct InputAssembly;
struct RHIBLASBuildDesc;
struct RHITLASBuildDesc;
struct TraceRaysDesc;

enum class RHICommandListState : u8
{
    Available, // Ready to be acquired.
    Recording, // Currently being recorded to.
    Submitted  // Submitted to GPU, waiting for completion.
};

class RHICommandListBase
{
public:
    explicit RHICommandListBase(QueueType type)
        : type(type)
    {
    }

    virtual void Open();
    virtual void Close();

    virtual void SetViewport(
        float x, float y, float width, float height, float minDepth = 0.0f, float maxDepth = 1.0f) = 0;
    virtual void SetScissor(i32 x, i32 y, u32 width, u32 height) = 0;

    virtual void SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState) = 0;
    virtual void SetPipelineState(const RHIComputePipelineState& computePipelineState) = 0;
    virtual void SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState) = 0;
    // Forgets the currently bound pipeline states, the next SetPipelineState will always bind.
    virtual void InvalidatePipelineState() = 0;

    virtual void SetLayout(CommandListBindPoint bindPoint, RHIResourceLayout& layout) = 0;
    virtual void SetConstants(CommandListBindPoint bindPoint, Span<const byte> constants) = 0;
    virtual void SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& resourceLayout) = 0;
    virtual void SetInputAssembly(InputAssembly inputAssembly) = 0;
    virtual void SetBlendConstants(std::array<float, 4> colorBlendConstants) = 0;
    virtual void SetStencilReference(u8 frontStencilReference, u8 backStencilReference) = 0;
    virtual void SetDepthBounds(float minDepthBounds, float maxDepthBounds) = 0;

    virtual RHITextureState GetClearTextureBarrierState(const TextureDesc& desc,
                                                        Span<const TextureClearRect> clearRects) = 0;
    virtual void ClearTexture(RHITexture& texture,
                              const TextureSubresource& subresource,
                              TextureUsage usage,
                              const TextureClearValue& clearValue,
                              Span<const TextureClearRect> clearRects) = 0;

    virtual void EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                              Span<const RHITextureBarrier> textureBarriers,
                              Span<const RHIGlobalBarrier> globalBarriers) = 0;

    // Need to be called before and after all draw commands with the same DrawBinding
    virtual void BeginRendering(const RHIDrawResources& resources) = 0;
    virtual void EndRendering() = 0;

    virtual void Draw(u32 vertexCount, u32 instanceCount = 1, u32 vertexOffset = 0, u32 instanceOffset = 0) = 0;
    virtual void DrawIndexed(
        u32 indexCount, u32 instanceCount = 1, u32 indexOffset = 0, i32 vertexOffset = 0, u32 instanceOffset = 0) = 0;

    virtual void SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers) = 0;
    virtual void SetIndexBuffer(const RHIIndexBufferView& indexBuffer) = 0;

    virtual void Dispatch(const std::array<u32, 3>& groupCount) = 0;
    virtual void DispatchMesh(const std::array<u32, 3>& groupCount) = 0;

    virtual void TraceRays(const TraceRaysDesc& rayTracingArgs,
                           const RHIRayTracingPipelineState& rayTracingPipelineState) = 0;

    virtual void GenerateMips(RHITexture& texture, const TextureSubresource& subresource) = 0;

    virtual QueryHandle BeginTimestampQuery() = 0;
    virtual void EndTimestampQuery(QueryHandle handle) = 0;
    virtual void ResolveTimestampQueries(u32 firstQuery, u32 queryCount) = 0;

    virtual void BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer) = 0;
    virtual void BuildTLAS(RHIAccelerationStructure& as,
                           RHIBuffer& scratchBuffer,
                           RHIBuffer& uploadBuffer,
                           const RHITLASBuildDesc& desc) = 0;

    // Copies the whole texture data from src to dst. These textures should have the same size, mips, slice, type,
    // format, etc...
    virtual void Copy(RHITexture& src, RHITexture& dst);
    // Copies from src to dst the various copy descriptions.
    virtual void Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescriptions) = 0;
    // Copies the whole contents of src to dst. Buffers need to have the same byte size.
    virtual void Copy(RHIBuffer& src, RHIBuffer& dst);
    // Copies the buffer from src to dst.
    virtual void Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription) = 0;
    // Copies the complete contents of the buffer to the dst texture.
    // This assumes the texture regions are contiguously arranged in the buffer. The whole content of the texture must
    // be in the buffer.
    virtual void Copy(RHIBuffer& src, RHITexture& dst);
    // Copies the different regions of buffers to dst texture regions.
    virtual void Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescs) = 0;

    // Copies a texture into a buffer.
    virtual void Copy(RHITexture& src, RHIBuffer& dst);
    // Copies a texture into a buffer using copyDescs.
    virtual void Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescs) = 0;

    virtual RHIScopedGPUEvent CreateScopedMarker(const char* label, std::array<float, 3> labelColor) = 0;

    QueueType GetQueue() const
    {
        return type;
    }

    RHICommandListState GetState() const
    {
        return state;
    }
    void SetState(RHICommandListState newState)
    {
        state = newState;
    }

    Span<const SyncToken> GetSyncTokens() const
    {
        return syncTokens;
    }
    void SetSyncTokens(Span<const SyncToken> tokens);

    bool IsOpen() const
    {
        return isOpen;
    }

    void UpdateTimestampQueryTokens(SyncToken token);

    void SetTimestampQueryPool(NonNullPtr<RHITimestampQueryPool> inQueryPool)
    {
        queryPool = inQueryPool;
    }

    [[nodiscard]] bool SupportsBindPoint(CommandListBindPoint bindPoint) const;

protected:
    QueueType type;

    RHICommandListState state = RHICommandListState::Available;
    std::vector<SyncToken> syncTokens;
    SyncToken submissionToken;

    RHITimestampQueryPool* queryPool = nullptr;
    std::vector<QueryHandle> queries;

    bool isOpen = false;
};

} // namespace vex