#pragma once

#include <atomic>
#include <chrono>
#include <expected>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/Containers/FreeList.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/DeviceSettings.h>
#include <Vex/Core/MappedMemory.h>
#include <Vex/Core/PhysicalDevice.h>
#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/Query.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/SwapChain.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/MoveOnlyFunction.h>
#include <Vex/Core/ViewDesc.h>
#include <Vex/Framework/ResourceHandles.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{
class UploadPool;
class TextureReadbackContext;
class CommandContext;
class CommandListPool;
class PipelineStateCache;
class TimestampQueryPool;
struct Texture;

using CPUCallback = MoveOnlyFunction<void()>;

struct GraphicsCreateDesc
{
    PlatformWindow platformWindow;
    // Enables or disables using a swapchain. If this is disabled, all calls to "Present" are invalid.
    bool useSwapChain = true;
    SwapChainDesc swapChainDesc;

    // Clear value to use for present textures.
    TextureClearValue presentTextureClearValue{ .color = { 0, 0, 0, 0 } };

    // Enables the GPU debug layer.
    bool enableGPUDebugLayer = !VEX_SHIPPING;
    // Enables GPU-based validation. Can be very costly in terms of performance.
    bool enableGPUBasedValidation = VEX_DEBUG;
    // Gives GPU resources debug names, visible in GPU capture tools.
    bool enableNamedGPUResources = !VEX_SHIPPING;

    // This specifies the device to use when desired. If unset the "best" device according to Vex will be picked
    std::optional<PhysicalDeviceInfo> specifiedDevice;

    // Static samplers are fixed at creation, the register number used in shaders is the index in this vector.
    // Samplers that need to change at runtime must be bindless samplers.
    std::vector<StaticTextureSampler> staticSamplers;

    // Allocates buffers and textures from large shared memory pages. When disabled, each one gets its own memory instead
    // (committed resources in DX12). This is slower, but can help when debugging memory issues.
    bool useCustomResourceAllocator = true;

    // This determines the byte size of the pages from which the memory of all buffers and textures is allocated. A
    // resource larger than this gets a page of its own. The default should be good for most applications.
    // A smaller value wastes less memory, but causes more native allocations (some Vulkan drivers only allow 4096).
    // Must be larger than 0.
    u64 allocatorPageSize = 256ULL * 1024ULL * 1024ULL;

    // Vex uses an internal pool for uploading data to the GPU, these are two parameters exposed to help with tweaking
    // how it behaves. The defaults should be good for most applications.

    // This determines the byte size per page inside the upload pool. Must be larger than 0.
    // A smaller value means slightly less memory usage, but more expensive allocations.
    // A larger value means slightly more memory usage, but cheaper allocations.
    u64 uploadPoolPageSize = 4ULL * 1024ULL * 1024ULL;

    // This determines how long an available page can remain idle before it is freed. A value of 0 never frees them.
    // A smaller value means slightly less memory usage, but more expensive allocations.
    // A larger value means slightly more memory usage, but cheaper allocations.
    std::chrono::milliseconds uploadPoolPageIdleTime = std::chrono::milliseconds{ 1000 };
};

class Graphics
{
public:
    explicit Graphics(const GraphicsCreateDesc& desc);
    ~Graphics();

    Graphics(const Graphics&) = delete;
    Graphics& operator=(const Graphics&) = delete;

    Graphics(Graphics&&) = delete;
    Graphics& operator=(Graphics&&) = delete;

    // Presents the current presentTexture to the swapchain. Will stall if the GPU's next backbuffer is not yet ready
    // (depends on your FrameBuffering). If you use an HDR swapchain, this will apply HDR conversions, if necessary,
    // before copying the present texture to the swapChain.
    // The present texture must be in the Present access.
    // Pass in the tokens of work done on other queues which wrote to the present texture (eg: async compute).
    void Present(Span<const SyncToken> dependencies = {});

    // Create a CommandContext in which GPU commands can be recorded. The command context must later on be submitted to
    // the GPU by calling vex::Graphics::Submit().
    [[nodiscard]] CommandContext CreateCommandContext(QueueType queueType);

    // Creates a new texture with the specified description.
    [[nodiscard]] Texture CreateTexture(TextureDesc textureDesc);

    // Destroys a texture, the handle passed in must be the one obtained from calling CreateTexture earlier.
    // Once destroyed, the handle passed in is invalid and should no longer be used.
    // Only waits for GPU work which was already submitted, use CommandContext::DestroyResourceAfterExecution if a
    // command context using it has yet to be submitted.
    void DestroyTexture(const Texture& texture);

    // Creates a new buffer with the specified description.
    [[nodiscard]] Buffer CreateBuffer(const BufferDesc& bufferDesc);

    // Destroys a buffer, the handle passed in must be the one obtained from calling CreateBuffer earlier.
    // Once destroyed, the handle passed in is invalid and should no longer be used.
    // Only waits for GPU work which was already submitted, use CommandContext::DestroyResourceAfterExecution if a
    // command context using it has yet to be submitted.
    void DestroyBuffer(const Buffer& buffer);

    // Creates an acceleration structure. Invalid for use in shaders until it is built with a CommandContext.
    [[nodiscard]] AccelerationStructure CreateAccelerationStructure(const AccelerationStructureDesc& asDesc);

    // Destroys an acceleration structure, the handle passed in must be the one obtained from calling
    // CreateAccelerationStructure earlier. Once destroyed, the handle passed in is invalid and should no longer be
    // used.
    // Only waits for GPU work which was already submitted, use CommandContext::DestroyResourceAfterExecution if a
    // command context using it has yet to be submitted.
    void DestroyAccelerationStructure(const AccelerationStructure& accelerationStructure);

    // Writes data to buffer memory. This only supports buffers with ResourceMemoryLocality::CPUWrite.
    [[nodiscard]] MappedMemory MapResource(const Buffer& buffer);

    // Obtains the specified sampler (creating it if it doesn't yet exist) for use as a bindless sampler in a shader.
    [[nodiscard]] BindlessHandle GetBindlessSampler(const BindlessTextureSampler& sampler);

    // Allows you to submit the command context to the GPU, receiving a SyncToken which can be optionally used to track
    // work completion.
    SyncToken Submit(CommandContext& ctx, Span<const SyncToken> dependencies = {});

    // Allows you to submit the command contexts to the GPU, receiving a SyncToken which can be optionally used to track
    // work completion.
    InlineVector<SyncToken, QueueTypes::Count> Submit(Span<CommandContext> commandContexts,
                                                      Span<const SyncToken> dependencies = {});

    // Has the passed-in sync token been executed on the GPU yet?
    [[nodiscard]] bool IsTokenComplete(const SyncToken& token) const;

    // Have the passed-in sync tokens been executed on the GPU yet?
    [[nodiscard]] bool AreTokensComplete(Span<const SyncToken> tokens) const;

    // Waits for the passed in token to be done.
    void WaitForTokenOnCPU(const SyncToken& syncToken);

    // Returns the most recently submitted sync token on each queue.
    std::array<SyncToken, QueueTypes::Count> GetMostRecentSyncTokens() const;

    // Flushes all currently submitted GPU commands.
    void FlushGPU();

    // Enables or disables vertical sync when presenting. Could lead to having to recreate the swapchain after the next
    // present.
    void SetUseVSync(bool useVSync);
    [[nodiscard]] bool GetUseVSync() const;

    // Determines if the swapchain is allowed to use an HDR format. Could lead to having to recreate the swapchain after
    // the next present.
    void SetUseHDRIfSupported(bool newValue);
    [[nodiscard]] bool GetUseHDRIfSupported() const;

    // Changes the preferred color space, although if unavailable Vex will fallback to other color spaces. Could lead to
    // having to recreate the swapchain after the next present.
    void SetPreferredHDRColorSpace(ColorSpace newValue);
    [[nodiscard]] ColorSpace GetPreferredHDRColorSpace() const;

    // Returns the currently used HDR color-space.
    [[nodiscard]] ColorSpace GetCurrentHDRColorSpace() const;

    // Called when the underlying window resizes, allows the swapchain to be resized.
    void OnWindowResized(u32 newWidth, u32 newHeight);
    [[nodiscard]] bool UsesSwapChain() const
    {
        return desc.useSwapChain;
    };

    // Obtains the current present texture handle. If the swapchain is enabled, Vex uses a present texture which is
    // copied to the backbuffer when presenting.
    [[nodiscard]] Texture GetCurrentPresentTexture();

    // Determines if the current RHI supports raytracing.
    [[nodiscard]] bool IsRayTracingSupported() const;

    // Settings which can be changed after creation, see DeviceRuntimeSettings.
    [[nodiscard]] DeviceRuntimeSettings& GetRuntimeSettings();

    // Returns Query or status if query is not yet ready
    [[nodiscard]] std::expected<Query, QueryStatus> GetTimestampValue(QueryHandle handle);

    // Returns the Vex supported physical devices
    static std::vector<PhysicalDeviceInfo> GetSupportedDevices();

private:
    void EnqueueCPUWork(CPUCallback&& callback, Span<const SyncToken> tokens);
    void ExecuteCPUWork();
    void PrepareCommandContextForSubmission(CommandContext& ctx);
    void Cleanup();

    RHITexture& GetRHITexture(TextureHandle textureHandle);
    RHIBuffer& GetRHIBuffer(BufferHandle bufferHandle);
    RHIAccelerationStructure& GetRHIAccelerationStructure(AccelerationStructureHandle asHandle);

    RHITextureView& GetRHIView(TextureHandle textureHandle, const TextureViewDesc& viewDesc);
    RHIBufferView& GetRHIView(BufferHandle bufferHandle, const BufferViewDesc& viewDesc);
    RHIBufferView& GetRHIView(AccelerationStructureHandle asHandle, const BufferViewDesc& viewDesc);

    void RecreatePresentTextures();

#define VEX_TRACK_COMMAND_CONTEXT_COUNTS !VEX_SHIPPING
    std::atomic_uint32_t openCommandContextCount;

    // Index of the current frame, possible values depends on buffering:
    //  {0} if single buffering
    //  {0, 1} if double buffering
    //  {0, 1, 2} if triple buffering
    // Only valid if the backend uses a swapchain and not able to be used for anything OTHER than consecutive
    // presents/backbuffers.
    u8 currentFrameIndex = 0;

    GraphicsCreateDesc desc;

    std::unique_ptr<RHI> rhi;

    // =========================================================================
    //  RHI RESOURCES (should be destroyed before rhi and their order matters)
    // =========================================================================

    std::unique_ptr<CommandListPool> commandPool;

    std::unique_ptr<PipelineStateCache> psCache;

    std::unique_ptr<RHISwapChain> swapChain;

    std::unique_ptr<TimestampQueryPool> queryPool;

    std::unique_ptr<UploadPool> uploadPool;

    struct TextureResourceEntry
    {
        std::unique_ptr<RHITexture> resource;
        std::unordered_map<TextureViewDesc, std::unique_ptr<RHITextureView>> views;

        BindlessHandle shaderRead;
        BindlessHandle shaderReadSRGB;
        BindlessHandle shaderReadWrite;
    };

    template <class Resource>
    struct BufferResourceEntry
    {
        std::unique_ptr<Resource> resource;
        std::unordered_map<BufferViewDesc, std::unique_ptr<RHIBufferView>> views;
    };

    FreeList<TextureResourceEntry, TextureHandle> textureRegistry;
    FreeList<BufferResourceEntry<RHIBuffer>, BufferHandle> bufferRegistry;
    FreeList<BufferResourceEntry<RHIAccelerationStructure>, AccelerationStructureHandle> accelerationStructureRegistry;

    std::vector<Texture> presentTextures;
    std::vector<SyncToken> presentTokens;

    struct PendingCPUWork
    {
        CPUCallback callback;
        std::vector<SyncToken> tokens;
    };
    std::vector<PendingCPUWork> pendingCPUWork;

    std::unordered_map<BindlessTextureSampler, BindlessHandle> bindlessSamplers;

    static constexpr u32 DefaultRegistrySize = 1024;

    friend class CommandContext;
    friend struct ResourceBindingUtils;
    friend class TextureReadbackContext;
    friend class BufferReadbackContext;

    friend struct Texture;
    friend struct Buffer;
    friend struct AccelerationStructure;

    friend struct NativeAccess;
};

} // namespace vex