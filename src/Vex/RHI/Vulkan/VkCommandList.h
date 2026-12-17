#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHITimestampQueryPool.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct RHIDrawResources;
}

namespace vex::vk
{
struct VkGPUContext;

class VkTexture;

class VkCommandList final : public RHICommandListBase
{
public:
    VkCommandList(NonNullPtr<VkGPUContext> ctx,
                  ::vk::UniqueCommandPool&& commandPool,
                  ::vk::UniqueCommandBuffer&& commandBuffer,
                  QueueType type);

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

    virtual QueryHandle BeginTimestampQuery() override;
    virtual void EndTimestampQuery(QueryHandle handle) override;
    virtual void ResolveTimestampQueries(u32 firstQuery, u32 queryCount) override;

    virtual void BuildBLAS(RHIAccelerationStructure& as, RHIBuffer& scratchBuffer) override;
    virtual void BuildTLAS(RHIAccelerationStructure& as,
                           RHIBuffer& scratchBuffer,
                           RHIBuffer& uploadBuffer,
                           const RHITLASBuildDesc& desc) override;

    using RHICommandListBase::Copy;
    virtual void Copy(RHITexture& src, RHITexture& dst, Span<const TextureCopyDesc> textureCopyDesc) override;
    virtual void Copy(RHIBuffer& src, RHIBuffer& dst, const BufferCopyDesc& bufferCopyDesc) override;
    virtual void Copy(RHIBuffer& src, RHITexture& dst, Span<const BufferTextureCopyDesc> copyDesc) override;
    virtual void Copy(RHITexture& src, RHIBuffer& dst, Span<const BufferTextureCopyDesc> copyDesc) override;

    ::vk::CommandBuffer GetNativeCommandList()
    {
        return *commandBuffer;
    }

    virtual RHIScopedGPUEvent CreateScopedMarker(const char* label, std::array<float, 3> labelColor) override;

private:
    NonNullPtr<VkGPUContext> ctx;
    bool emitGPUScopedEvents = false;
    ::vk::UniqueCommandPool commandPool;
    ::vk::UniqueCommandBuffer commandBuffer;

    bool isRendering = false;

    std::optional<::vk::Viewport> cachedViewport{};
    std::optional<::vk::Rect2D> cachedScissor{};

    std::vector<::vk::ImageMemoryBarrier2> scratchImageBarriers;

    std::optional<::vk::PipelineLayout> currentPipelineLayout{};

    // Vulkan keeps one bound pipeline per bind point.
    ::vk::Pipeline boundGraphicsPipeline;
    ::vk::Pipeline boundComputePipeline;
    ::vk::Pipeline boundRayTracingPipeline;

    friend class VkRHI;
};

} // namespace vex::vk