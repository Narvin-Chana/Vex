#pragma once

#include <array>
#include <vector>

#include <Vex/Core/Barrier.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Query.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/ResourceCopy.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

struct InputAssembly;
struct RHIBufferBarrier;
struct RHIBufferView;
struct RHIDrawResources;
struct RHIIndexBufferView;
struct RHITextureBarrier;
struct RHITLASBuildDesc;
struct TraceRaysDesc;

enum class RHICommandListState : u8
{
    Available, // Ready to be acquired.
    Recording, // Currently being recorded to.
    Submitted  // Submitted to GPU, waiting for completion.
};

class RHICommandList : public RHIObject
{
public:
    RHICommandList(const RHICommandList&) = delete;
    RHICommandList& operator=(const RHICommandList&) = delete;
    RHICommandList(RHICommandList&&) = delete;
    RHICommandList& operator=(RHICommandList&&) = delete;

    void Open();
    void Close();

    void SetViewport(float x, float y, float width, float height, float minDepth = 0.0f, float maxDepth = 1.0f);
    void SetScissor(i32 x, i32 y, u32 width, u32 height);

    void SetPipelineState(const RHIGraphicsPipelineState& graphicsPipelineState);
    void SetPipelineState(const RHIComputePipelineState& computePipelineState);
    void SetPipelineState(const RHIRayTracingPipelineState& rayTracingPipelineState);
    // Forgets the currently bound pipeline states, the next SetPipelineState will always bind.
    void InvalidatePipelineState();

    void SetLayout(CommandListBindPoint bindPoint, RHIResourceLayout& layout);
    void SetConstants(CommandListBindPoint bindPoint, Span<const byte> constants);
    void SetDescriptorPool(RHIDescriptorPool& descriptorPool, RHIResourceLayout& resourceLayout);
    void SetInputAssembly(InputAssembly inputAssembly);
    void SetBlendConstants(std::array<float, 4> colorBlendConstants);
    void SetStencilReference(u8 frontStencilReference, u8 backStencilReference);
    void SetDepthBounds(float minDepthBounds, float maxDepthBounds);

    // TODO: remove from the RHI, clears will always use the render target or depth write access.
    TextureState GetClearTextureBarrierState(const TextureDesc& desc, Span<const TextureClearRect> clearRects);
    void ClearTexture(RHITexture& texture,
                      const TextureSubresource& subresource,
                      TextureUsage usage,
                      Span<const NonNullPtr<RHIView>> mipViews,
                      const TextureClearValue& clearValue,
                      Span<const TextureClearRect> clearRects);

    void EmitBarriers(Span<const RHIBufferBarrier> bufferBarriers,
                      Span<const RHITextureBarrier> textureBarriers,
                      Span<const GlobalBarrier> globalBarriers);

    // Need to be called before and after all draw commands with the same DrawBinding
    void BeginRendering(const RHIDrawResources& resources);
    void EndRendering();

    void Draw(u32 vertexCount, u32 instanceCount = 1, u32 vertexOffset = 0, u32 instanceOffset = 0);
    void DrawIndexed(
        u32 indexCount, u32 instanceCount = 1, u32 indexOffset = 0, i32 vertexOffset = 0, u32 instanceOffset = 0);

    void SetVertexBuffers(u32 startSlot, Span<const RHIBufferView> vertexBuffers);
    void SetIndexBuffer(const RHIIndexBufferView& indexBuffer);

    void Dispatch(const std::array<u32, 3>& groupCount);
    void DispatchMesh(const std::array<u32, 3>& groupCount);

    void TraceRays(const TraceRaysDesc& rayTracingArgs, const RHIRayTracingPipelineState& rayTracingPipelineState);

    // TODO: remove from the RHI, Vex will use its compute mip generation on both backends.
    void GenerateMips(RHITexture& texture, const TextureSubresource& subresource);

    QueryHandle BeginTimestampQuery();
    void EndTimestampQuery(QueryHandle handle);
    void ResolveTimestampQueries(u32 firstQuery, u32 queryCount);

    void BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer);
    void BuildTLAS(RHIAccelerationStructure& as,
                   RHIBuffer& scratchBuffer,
                   RHIBuffer& uploadBuffer,
                   const RHITLASBuildDesc& desc);

    // Copies the whole texture data from src to dst. These textures should have the same size, mips, slice, type,
    // format, etc...
    void Copy(RHITexture& src, RHITexture& dst);
    // Copies from src to dst the various copy descriptions.
    void Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDescriptions);
    // Copies the whole contents of src to dst. Buffers need to have the same byte size.
    void Copy(RHIBuffer& src, RHIBuffer& dst);
    // Copies the buffer from src to dst.
    void Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDescription);
    // Copies the complete contents of the buffer to the dst texture.
    // This assumes the texture regions are contiguously arranged in the buffer. The whole content of the texture must
    // be in the buffer.
    void Copy(RHIBuffer& src, RHITexture& dst);
    // Copies the different regions of buffers to dst texture regions.
    void Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDescs);

    // Copies a texture into a buffer.
    void Copy(RHITexture& src, RHIBuffer& dst);
    // Copies a texture into a buffer using copyDescs.
    void Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDescs);

    void BeginEvent(const char* label, std::array<float, 3> color);
    void EndEvent();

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
    explicit RHICommandList(QueueType type)
        : type(type)
    {
    }

    QueueType type;

    RHICommandListState state = RHICommandListState::Available;
    std::vector<SyncToken> syncTokens;
    SyncToken submissionToken;

    RHITimestampQueryPool* queryPool = nullptr;
    std::vector<QueryHandle> queries;

    bool isOpen = false;
    bool emitGPUScopedEvents = false;

private:
    void BeginRecording();
    void EndRecording();
    void EmitBeginEvent(const char* label, std::array<float, 3> color);
    void EmitEndEvent();
};

} // namespace vex