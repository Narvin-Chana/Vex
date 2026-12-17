#pragma once

#include <bitset>
#include <optional>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/ResourceCopy.h>
#include <Vex/Core/ShaderView.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/MagicEnum.h>
#include <Vex/Core/Utility/MovablePtr.h>
#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Framework/BuildAccelerationStructure.h>
#include <Vex/Framework/ResourceCleanup.h>
#include <Vex/Framework/ResourceReadbackContext.h>
#include <Vex/Framework/ScopedGPUEvent.h>
#include <Vex/Framework/TextureStateMap.h>

#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIPipelineState.h>
#include <Vex/RHI/RHITimestampQueryPool.h>

namespace vex
{
struct TraceRaysDesc;
struct RayTracingShaderCollection;

class Graphics;
struct ConstantBinding;
struct ResourceBinding;
struct Texture;
struct Buffer;
struct TextureClearValue;

class CommandContext
{
    CommandContext(NonNullPtr<Graphics> graphics,
                   NonNullPtr<RHICommandList> cmdList,
                   NonNullPtr<RHITimestampQueryPool> queryPool);

public:
    ~CommandContext();
    CommandContext(const CommandContext&) = delete;
    CommandContext& operator=(const CommandContext&) = delete;
    CommandContext(CommandContext&&) = default;
    CommandContext& operator=(CommandContext&&) = default;

    [[nodiscard]] QueueType GetQueue() const;

    // Sets the viewport dimensions.
    void SetViewport(float x, float y, float width, float height, float minDepth = 0.0f, float maxDepth = 1.0f);
    // Sets the viewport scissor.
    void SetScissor(i32 x, i32 y, u32 width, u32 height);

    // Clears a texture, by default will use the texture's ClearColor and clear the entire texture.
    void ClearTexture(const Texture& texture,
                      const std::optional<TextureClearValue>& textureClearValue = std::nullopt,
                      const TextureSubresource& subresource = {},
                      Span<const TextureClearRect> clearRects = {});

    // Performs a draw call.
    void Draw(const DrawDesc& drawDesc,
              const DrawResourceBinding& drawBindings,
              ConstantBinding constants,
              Span<const ResourceBinding> trackedResources,
              u32 vertexCount,
              u32 instanceCount = 1,
              u32 vertexOffset = 0,
              u32 instanceOffset = 0);

    // Performs an indexed draw call.
    void DrawIndexed(const DrawDesc& drawDesc,
                     const DrawIndexedResourceBinding& drawBindings,
                     ConstantBinding constants,
                     Span<const ResourceBinding> trackedResources,
                     u32 indexCount,
                     u32 instanceCount = 1,
                     u32 indexOffset = 0,
                     i32 vertexOffset = 0,
                     u32 instanceOffset = 0);

    // Not yet implemented
    void DrawIndirect();

    // Not yet implemented
    void DrawIndexedIndirect();

    // Dispatches a compute shader.
    void Dispatch(const ShaderView& computeShader,
                  ConstantBinding constants,
                  Span<const ResourceBinding> trackedResources,
                  std::array<u32, 3> groupCount);

    // Not yet implemented
    void DispatchIndirect();

    // Dispatches a mesh shader draw call.
    void DispatchMesh(const DispatchMeshDesc& drawDesc,
                      const DrawResourceBinding& drawBindings,
                      const std::array<u32, 3>& groupCount,
                      ConstantBinding constants,
                      Span<const ResourceBinding> trackedResources);

    // Dispatches a ray tracing pass.
    void TraceRays(const RayTracingShaderCollection& rayTracingShaderCollection,
                   ConstantBinding constants,
                   Span<const ResourceBinding> trackedResources,
                   const TraceRaysDesc& rayTracingArgs);

    // Fills in mipCount lower resolution mips with downsampled version of the start mip.
    void GenerateMips(const TextureBinding& textureBinding);

    // ---------------------------------------------------------------------------------------------------------------
    // Resource Copy - Will automatically transition the resources into the correct states.
    // ---------------------------------------------------------------------------------------------------------------

    // Copies the entirety of the source texture (all mips and array levels) to the destination texture.
    void Copy(const Texture& source, const Texture& destination);
    // Copies a region of the source texture to the destination texture.
    void Copy(const Texture& source, const Texture& destination, const TextureCopyDesc& textureCopyDescription);
    // Copies multiple regions of the source texture to the destination texture.
    void Copy(const Texture& source, const Texture& destination, Span<const TextureCopyDesc> textureCopyDescriptions);
    // Copies the entirety of the source buffer to the destination buffer.
    void Copy(const Buffer& source, const Buffer& destination);
    // Copies the specified region from the source buffer to the destination buffer.
    void Copy(const Buffer& source, const Buffer& destination, const BufferCopyDesc& bufferCopyDescription);
    // Copies the contents of the buffer to the specified texture.
    void Copy(const Buffer& source, const Texture& destination);
    // Copies the contents of the buffer to a specified region in the texture.
    void Copy(const Buffer& source, const Texture& destination, const BufferTextureCopyDesc& bufferToTextureCopyDesc);
    // Copies the contents of the buffer to multiple specified regions in the texture.
    void Copy(const Buffer& source,
              const Texture& destination,
              Span<const BufferTextureCopyDesc> bufferToTextureCopyDescs);
    // Copies the contents of the texture to the destination buffer.
    void Copy(const Texture& source, const Buffer& destination);
    // Copies the contents of the texture to the destination buffer as specified by the regions defined in the copy
    // descriptions.
    void Copy(const Texture& source,
              const Buffer& destination,
              Span<const BufferTextureCopyDesc> bufferToTextureCopyDescs);

    // ---------------------------------------------------------------------------------------------------------------
    // Buffer Data Operations
    // ---------------------------------------------------------------------------------------------------------------

    // Enqueues data to be uploaded to a specific region inside the destination buffer, using a staging buffer when
    // necessary.
    void EnqueueDataUpload(const Buffer& buffer,
                           Span<const byte> data,
                           const BufferRegion& region = BufferRegion::FullBuffer());

    // Enqueues a readback operation on the GPU and returns the buffer in which the data can be read.
    // Will automatically create a staging buffer with the appropriate size
    BufferReadbackContext EnqueueDataReadback(const Buffer& srcBuffer,
                                              const BufferRegion& region = BufferRegion::FullBuffer());

    // ---------------------------------------------------------------------------------------------------------------
    // Texture Data Operations
    // ---------------------------------------------------------------------------------------------------------------

    // Enqueues data to be uploaded to a texture, using a staging buffer when necessary.
    // This allows for multiple uploads to various regions inside the texture.
    // The uploadRegions should match the layout of the tightly packed 'data' parameter.
    // If the uploadRegions are empty, we suppose that you intend to upload to the entirety of the texture.
    void EnqueueDataUpload(const Texture& texture,
                           Span<const byte> packedData,
                           Span<const TextureRegion> textureRegions);
    // Enqueues data to be uploaded to a texture, using a staging buffer when necessary.
    void EnqueueDataUpload(const Texture& texture,
                           Span<const byte> packedData,
                           const TextureRegion& textureRegion = TextureRegion::AllMips());

    // Enqueues for the entirety of a texture to be readback from the GPU to the specified output.
    // Will automatically use a staging buffer if necessary.
    TextureReadbackContext EnqueueDataReadback(const Texture& srcTexture, Span<const TextureRegion> textureRegions);
    // Enqueues for the entirety of a texture to be readback from the GPU to the specified output.
    // Will automatically use a staging buffer if necessary.
    TextureReadbackContext EnqueueDataReadback(const Texture& srcTexture,
                                               const TextureRegion& textureRegion = TextureRegion::AllMips());

    // ---------------------------------------------------------------------------------------------------------------
    // Acceleration Structure Operations
    // ---------------------------------------------------------------------------------------------------------------

    // Builds a Bottom Level Acceleration Structure for Hardware Ray Tracing, by uploading the passed in Geometry.
    void BuildBLAS(const AccelerationStructure& accelerationStructure, const BLASBuildDesc& desc);
    // TODO(https://trello.com/c/LUYWkd2L): add batched tlas / blas build
    // void BuildBLAS(Span<std::pair<const AccelerationStructure&, const BLASBuildDesc&>> blasToBuild);

    // Builds a Top Level Acceleration Structure for Hardware Ray Tracing, by uploading the passed in Instances.
    void BuildTLAS(const AccelerationStructure& accelerationStructure, const TLASBuildDesc& desc);
    // TODO(https://trello.com/c/LUYWkd2L): add batched tlas / blas build
    // void BuildTLAS(Span<std::pair<const AccelerationStructure&, const TLASBuildDesc&>> tlasToBuild);

    // ---------------------------------------------------------------------------------------------------------------

    // Useful for calling native API draws when wanting to render to a specific Render Target. Allows the passed in
    // lambda to be executed in a draw scope.
    void ExecuteInDrawContext(const DrawResourceBinding& drawBindings,
                              Span<const ResourceBinding> trackedResources,
                              const std::function<void()>& callback);

    QueryHandle BeginTimestampQuery();
    void EndTimestampQuery(QueryHandle handle);

    // Returns an object which will scope a set of commands to label them for a external debug tool such as RenderDoc or
    // Pix.
    ScopedGPUEvent CreateScopedGPUEvent(const char* markerLabel, std::array<float, 3> color = { 1, 1, 1 });

    // ---------------------------------------------------------------------------------------------------------------

    // Will destroy the passed in buffer once this command context's work has finished.
    void DestroyResourceAfterExecution(const Buffer& buffer);
    // Will destroy the passed in texture once this command context's work has finished.
    void DestroyResourceAfterExecution(const Texture& texture);
    // Will destroy the passed in acceleration structure once this command context's work has finished.
    void DestroyResourceAfterExecution(const AccelerationStructure& as);

    // ---------------------------------------------------------------------------------------------------------------
    // Advanced Operations, should be used with care!
    // ---------------------------------------------------------------------------------------------------------------

    // ---------------------------------------------------------------------------------------------------------------
    // Manual synchronization is typically unnecessary as long as you use the "tracked resources" provided by
    // Draw/Dispatch/TraceRays. In the cases it is necessary we still expose it here.

    void Barrier(const Buffer& buffer, RHIBarrierAccess access);
    void Barrier(const Texture& texture, RHIBarrierAccess access, const TextureSubresource& subresource = {});
    void Barrier(const AccelerationStructure& as, RHIBarrierAccess access);

    // ---------------------------------------------------------------------------------------------------------------

    // Returns the RHI command list associated with this context allowing for access to the native
    // CommandList/CommandContext (you should avoid using this unless you know what you are doing).
    RHICommandList& GetRHICommandList() const;

private:
    static constexpr u64 BarrierSyncCount = std::to_underlying(RHIBarrierSync::Clear) + 1;
    using BarrierSyncMask = std::bitset<BarrierSyncCount>;

    TextureStateMap& GetOrFetchTextureState(TextureHandle handle);

    void FlushBarriers();
    void EnqueueTextureBarrier(const Texture& texture,
                               const TextureSubresource& subresource,
                               RHIBarrierSync dstSync,
                               RHIBarrierAccess dstAccess,
                               RHITextureLayout dstLayout);
    void EnqueueGlobalBarrier(const RHIGlobalBarrier& globalBarrier);

    void SynchronizeBufferAccesses(RHIBarrierSync syncStage,
                                   RHIBarrierAccess writeAccess = RHIBarrierAccess::NoAccess,
                                   bool readsAccelerationStructure = false);

    void InferResourceBarriers(RHIBarrierSync syncStage, Span<const ResourceBinding> resources);
    void BarrierDrawResources(const DrawResourceBinding& drawBindings,
                              const DepthStencilState* depthStencilState = nullptr);

    // Creates a temporary staging buffer that will be destroyed once the command context is done executing.
    Buffer CreateTemporaryStagingBuffer(const std::string& name,
                                        u64 byteSize,
                                        Flags<BufferUsage> additionalUsages = BufferUsage::None);

    // Creates a temporary buffer that will be destroyed once the command context is done executing.
    Buffer CreateTemporaryBuffer(const BufferDesc& desc);

    std::optional<RHIDrawResources> PrepareDrawCall(DrawDesc desc,
                                                    const DrawResourceBinding& drawBindings,
                                                    ConstantBinding constants,
                                                    Span<const ResourceBinding> trackedResources,
                                                    std::optional<IndexFormat> indexFormat = std::nullopt);

    std::optional<RHIDrawResources> PrepareDispatchMeshCall(DispatchMeshDesc desc,
                                                            const DrawResourceBinding& drawBindings,
                                                            ConstantBinding constants,
                                                            Span<const ResourceBinding> trackedResources);

    void CheckViewportAndScissor() const;

    void SetIndexBuffer(const IndexBufferBinding& indexBuffer) const;

    void SetDescriptorPool() const;
    void SetResourceLayout(CommandListBindPoint bindPoint);
    void SetConstants(CommandListBindPoint bindPoint, const ConstantBinding& constants) const;

    NonNullPtr<Graphics> graphics;
    MovablePtr<RHICommandList> cmdList;
    std::unordered_map<TextureHandle, TextureStateMap> textureStates;
    std::unordered_set<Texture, TextureHandleHash> touchedTextures;

    // Temporary resources (eg: staging resources) that will be marked for destruction once this command list is
    // submitted.
    std::vector<Buffer> temporaryBuffers;
    std::vector<Texture> temporaryTextures;
    std::vector<AccelerationStructure> temporaryAccelerationStructures;
    std::vector<CleanupVariant> temporaryResources;
    std::vector<RHIDeferredRelease> deferredReleases;

    // Tokens of the readbacks enqueued by this command context. We update them once the command list is submitted.
    std::vector<ReadbackSubmissionToken> readbackSubmissionTokens;

    // Used to avoid resetting the same state multiple times which can be costly on certain hardware.
    // In general draws and dispatches are recommended to be grouped by PSO, so this caching can be very efficient
    // versus binding everything each time.
    // Pipeline states are cached by the RHI command list, as the binding rules differ per graphics API.
    std::optional<InputAssembly> cachedInputAssembly;
    std::array<std::optional<u32>, magic_enum::enum_count<CommandListBindPoint>()> cachedLayoutVersions;

    // Pending barriers, which are emitted only when the user performs a GPU operation (ie. draw call, dispatch, ...) or
    // submits the command context.
    std::vector<RHIBufferBarrier> pendingBufferBarriers;
    std::vector<RHITextureBarrier> pendingTextureBarriers;
    std::vector<RHIGlobalBarrier> pendingGlobalBarriers;

    BarrierSyncMask bufferWriteSyncedStages = BarrierSyncMask{}.set();
    BarrierSyncMask accelerationStructureSyncedStages = BarrierSyncMask{}.set();

    bool hasInitializedViewport = false;
    bool hasInitializedScissor = false;

    friend class Graphics;
};

} // namespace vex