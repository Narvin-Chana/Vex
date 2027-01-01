#include "Graphics.h"

#include <algorithm>
#include <array>
#include <ranges>
#include <utility>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Framework/CommandContext.h>
#include <Vex/Framework/CommandListPool.h>
#include <Vex/Framework/PipelineStateCache.h>
#include <Vex/Framework/TimestampQueryPool.h>
#include <Vex/Framework/UploadPool.h>
#include <Vex/Framework/Utility/Validation.h>
#include <VexMacros.h>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIBarrier.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHIBufferView.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHIDescriptorPool.h>
#include <Vex/RHI/RHIObject.h>
#include <Vex/RHI/RHIPhysicalDevice.h>
#include <Vex/RHI/RHISwapChain.h>
#include <Vex/RHI/RHITexture.h>
#include <Vex/RHI/RHITextureView.h>

namespace vex
{

Graphics* GGraphics = nullptr;

namespace Graphics_Internal
{

template <class EntryT>
static void AppendForDestruction(EntryT entry, std::vector<std::unique_ptr<RHIObject>>& objects)
{
    for (auto& view : entry.views | std::views::values)
    {
        objects.push_back(std::move(view));
    }
    objects.push_back(std::move(entry.resource));
}

static void DestroyInOrder(std::vector<std::unique_ptr<RHIObject>>& objects)
{
    for (std::unique_ptr<RHIObject>& object : objects)
    {
        object.reset();
    }
}

static void ValidateView(RHI& rhi, const RHITexture& texture, const TextureViewDesc& viewDesc)
{
    if (viewDesc.usage == TextureUsage::ShaderRead || viewDesc.usage == TextureUsage::ShaderReadWrite)
    {
        ValidationUtil::ValidateTextureShaderView(texture.GetDesc(), viewDesc);
    }
}

static void ValidateView(RHI& rhi, const RHIBuffer& buffer, const BufferViewDesc& viewDesc)
{
    ValidationUtil::ValidateBufferShaderView(buffer.GetDesc(), viewDesc, rhi.GetPhysicalDevice());
}

template <class ResourceT, class ViewDescT, class ViewT>
static ViewT& GetOrCreateView(RHI& rhi,
                              std::unordered_map<ViewDescT, std::unique_ptr<ViewT>>& views,
                              ResourceT& resource,
                              const ViewDescT& viewDesc)
{
    std::unique_ptr<ViewT>& view = views[viewDesc];
    if (!view)
    {
        ValidateView(rhi, resource, viewDesc);
        view = rhi.CreateView(resource, viewDesc);
    }
    return *view;
}

static CreateRHIDesc MakeRHIDesc(const GraphicsCreateDesc& desc)
{
    ValidationUtil::ValidateStaticSamplers(desc.staticSamplers);
    return {
        .windowHandle = desc.platformWindow.windowHandle,
        .creation = { .enableGPUDebugLayer = desc.enableGPUDebugLayer,
                      .enableGPUBasedValidation = desc.enableGPUBasedValidation,
                      .enableNamedGPUResources = desc.enableNamedGPUResources,
                      .useCustomResourceAllocator = desc.useCustomResourceAllocator,
                      .allocatorPageSize = desc.allocatorPageSize },
        .specifiedDevice = desc.specifiedDevice,
        .staticSamplers = desc.staticSamplers,
    };
}

} // namespace Graphics_Internal

Graphics::Graphics(const GraphicsCreateDesc& desc)
    : desc(desc)
    , rhi(CreateRHI(Graphics_Internal::MakeRHIDesc(desc)))
    , textureRegistry(DefaultRegistrySize)
    , bufferRegistry(DefaultRegistrySize)
{
    VEX_ASSERT(GGraphics == nullptr, "Cannot create more than one Graphics at a time.");
    GGraphics = this;

    VEX_LOG(Info, "Creating Vex Graphics Backend with API Support:\n\tDX12: {} Vulkan: {}", VEX_DX12, VEX_VULKAN);

    std::string vexTargetName;
    if constexpr (VEX_DEBUG)
    {
        vexTargetName = "Debug (no optimizations with debug symbols)";
    }
    else if constexpr (VEX_DEVELOPMENT)
    {
        vexTargetName = "Development (full optimizations with debug symbols)";
    }
    else if constexpr (VEX_SHIPPING)
    {
        vexTargetName = "Shipping (full optimizations with no debug symbols)";
    }
    VEX_LOG(Info, "Running Vex in {}", vexTargetName);

    if (desc.useSwapChain)
    {
        VEX_LOG(Info,
                "Created graphics backend with width {} and height {}.",
                desc.platformWindow.width,
                desc.platformWindow.height);
    }
    else
    {
        VEX_LOG(Info, "Created headless graphics backend.");
    }

    commandPool = std::make_unique<CommandListPool>(*rhi);

    psCache = std::make_unique<PipelineStateCache>(*rhi);

    queryPool = std::make_unique<TimestampQueryPool>(*rhi);

    uploadPool = std::make_unique<UploadPool>(*rhi, desc.uploadPoolPageSize, desc.uploadPoolPageIdleTime);

    if (desc.useSwapChain)
    {
        swapChain = rhi->CreateSwapChain(this->desc.swapChainDesc, desc.platformWindow);

        RecreatePresentTextures();
    }
}

Graphics::~Graphics()
{
    // Wait for work to be done before starting the deletion of resources.
    FlushGPU();

    GGraphics = nullptr;
}

void Graphics::Present(Span<const SyncToken> dependencies)
{
    if (!desc.useSwapChain)
    {
        VEX_LOG(Fatal, "Cannot present without using a swapchain!");
    }

    // Make sure the ((n - FRAME_BUFFERING) % FRAME_BUFFERING) present has finished before presenting anew.
    // TODO: Reasses the necessity of this
    // See: https://trello.com/c/E3ipWUc7
    rhi->WaitForTokenOnCPU(presentTokens[currentFrameIndex]);

    if (std::unique_ptr<RHITexture> backBuffer = swapChain->AcquireBackBuffer(currentFrameIndex))
    {
        // Open a new command list that will be used to copy the presentTexture to the backbuffer, and presenting.
        // The user must have left the present texture in the Present access.
        RHITexture& presentTexture = GetRHITexture(GetCurrentPresentTexture().handle);

        // Validate backbuffer/present texture dimensions, a copy won't work if the textures don't have the same size.
        VEX_ASSERT(backBuffer->GetDesc().width == presentTexture.GetDesc().width &&
                       backBuffer->GetDesc().height == presentTexture.GetDesc().height,
                   "The backbuffer's dimensions ({}x{}) don't match the present texture's dimensions ({}x{}). Make "
                   "sure that you are correctly handling resizing!",
                   backBuffer->GetDesc().width,
                   backBuffer->GetDesc().height,
                   presentTexture.GetDesc().width,
                   presentTexture.GetDesc().height);

        // Copy the present texture to the backbuffer.
        // Must be a graphics queue in order to be able to move the backbuffer to the present layout.
        NonNullPtr<RHICommandList> cmdList = commandPool->GetOrCreateCommandList(QueueType::Graphics);
        cmdList->Open();

        // We can ignore the swapchain's previous contents since we overwrite its entire content with the present
        // texture.
        RHITextureBarrier backBufferBarrier{
            .texture = *backBuffer,
            .subresource = {},
            .barrier = { .srcSync = BarrierSync::None,
                         .dstSync = BarrierSync::Copy,
                         .srcAccess = BarrierAccess::NoAccess,
                         .dstAccess = BarrierAccess::CopyDest },
            .srcLayout = TextureLayout::Undefined,
            .dstLayout = TextureLayout::CopyDest,
        };
        cmdList->EmitBarriers({}, { backBufferBarrier }, {});
        cmdList->Copy(presentTexture, *backBuffer);

        backBufferBarrier = {
            .texture = *backBuffer,
            .subresource = {},
            .barrier = { .srcSync = BarrierSync::Copy,
                         .dstSync = BarrierSync::None,
                         .srcAccess = BarrierAccess::CopyDest,
                         .dstAccess = BarrierAccess::NoAccess },
            .srcLayout = TextureLayout::CopyDest,
            .dstLayout = TextureLayout::Present,
        };
        cmdList->EmitBarriers({}, { backBufferBarrier }, {});
        cmdList->Close();

        presentTokens[currentFrameIndex] = swapChain->Present(currentFrameIndex, *rhi, cmdList, dependencies);
        commandPool->OnCommandListsSubmitted({ &cmdList, 1 }, presentTokens[currentFrameIndex]);
    }

    currentFrameIndex = (currentFrameIndex + 1) % std::to_underlying(desc.swapChainDesc.frameBuffering);

    // If our swapchain is stale, we must recreate it.
    if (swapChain->NeedsRecreation() && swapChain->CanRecreate())
    {
        VEX_LOG(Warning,
                "Swapchain is stale meaning it must be recreated. This can occur when changes occur with the "
                "output display, or changes to settings relating to HDR/Color Spaces.");
        FlushGPU();
        swapChain->RecreateSwapChain(desc.platformWindow.width, desc.platformWindow.height);
        // We can now update our present textures to match the swapchain's potentially new format.
        RecreatePresentTextures();
    }
    else
    {
        Cleanup();
    }
}

CommandContext Graphics::CreateCommandContext(QueueType queueType)
{
#if VEX_TRACK_COMMAND_CONTEXT_COUNTS
    ++openCommandContextCount;
#endif
    return CommandContext{ *this, commandPool->GetOrCreateCommandList(queueType) };
}

Texture Graphics::CreateTexture(TextureDesc textureDesc)
{
    ValidationUtil::ValidateTextureDesc(textureDesc);
    if (textureDesc.mips == 0)
    {
        textureDesc.mips =
            ByteUtil::ComputeMipCount(std::make_tuple(textureDesc.width, textureDesc.height, textureDesc.GetDepth()));
    }

    TextureHandle handle = textureRegistry.AllocateElement({ .resource = rhi->CreateTexture(textureDesc) });
    auto& entry = textureRegistry[handle];

    // Fill in the default views if usage allows for this.
    if (textureDesc.usage.IsSet(TextureUsage::ShaderRead))
    {
        entry.shaderRead =
            GetRHIView(handle,
                       TextureViewDesc::Create(textureDesc, TextureSubresource{}, TextureUsage::ShaderRead, false))
                .GetBindlessHandle();
        if (FormatUtil::HasSRGBEquivalent(textureDesc.format))
        {
            entry.shaderReadSRGB =
                GetRHIView(handle,
                           TextureViewDesc::Create(textureDesc, TextureSubresource{}, TextureUsage::ShaderRead, true))
                    .GetBindlessHandle();
        }
    }
    if (textureDesc.usage.IsSet(TextureUsage::ShaderReadWrite))
    {
        entry.shaderReadWrite =
            GetRHIView(handle,
                       TextureViewDesc::Create(textureDesc, { .mipCount = 1 }, TextureUsage::ShaderReadWrite, false))
                .GetBindlessHandle();
    }

    return Texture{ .handle = handle };
}

void Graphics::DestroyTexture(const Texture& texture)
{
    using namespace Graphics_Internal;

    if (!texture.handle.IsValid())
    {
        return;
    }
    std::vector<std::unique_ptr<RHIObject>> objects;
    AppendForDestruction(*textureRegistry.ExtractElement(texture.handle), objects);
    EnqueueCPUWork([objects = std::move(objects)]() mutable { DestroyInOrder(objects); },
                   rhi->GetMostRecentSyncTokenPerQueue());
}

Buffer Graphics::CreateBuffer(const BufferDesc& bufferDesc)
{
    ValidationUtil::ValidateBufferDesc(bufferDesc);

    return { .handle = bufferRegistry.AllocateElement({ .resource = rhi->CreateBuffer(bufferDesc) }) };
}

void Graphics::DestroyBuffer(const Buffer& buffer)
{
    using namespace Graphics_Internal;

    if (!buffer.handle.IsValid())
    {
        return;
    }
    std::vector<std::unique_ptr<RHIObject>> objects;
    AppendForDestruction(*bufferRegistry.ExtractElement(buffer.handle), objects);
    EnqueueCPUWork([objects = std::move(objects)]() mutable { DestroyInOrder(objects); },
                   rhi->GetMostRecentSyncTokenPerQueue());
}

AccelerationStructure Graphics::CreateAccelerationStructure(const AccelerationStructureDesc& asDesc)
{
    VEX_CHECK(rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing),
              "Your GPU does not support ray tracing, unable to create an acceleration structure!");
    return { .handle = accelerationStructureRegistry.AllocateElement({ .resource = rhi->CreateAS(asDesc) }) };
}

void Graphics::DestroyAccelerationStructure(const AccelerationStructure& accelerationStructure)
{
    using namespace Graphics_Internal;

    if (!accelerationStructure.handle.IsValid())
    {
        return;
    }
    std::vector<std::unique_ptr<RHIObject>> objects;
    AppendForDestruction(*accelerationStructureRegistry.ExtractElement(accelerationStructure.handle), objects);
    EnqueueCPUWork([objects = std::move(objects)]() mutable { DestroyInOrder(objects); },
                   rhi->GetMostRecentSyncTokenPerQueue());
}

MappedMemory Graphics::MapResource(const Buffer& buffer)
{
    RHIBuffer& rhiBuffer = GetRHIBuffer(buffer.handle);

    if (rhiBuffer.GetDesc().memoryLocality != ResourceMemoryLocality::CPUWrite &&
        rhiBuffer.GetDesc().memoryLocality != ResourceMemoryLocality::CPURead)
    {
        VEX_LOG(Fatal, "A non CPU-visible buffer cannot be mapped to.");
    }

    return MappedMemory{ rhiBuffer.GetMappedData() };
}

BindlessHandle Graphics::GetBindlessSampler(const BindlessTextureSampler& sampler)
{
    auto& handle = bindlessSamplers[sampler];
    if (handle.IsValid())
    {
        return bindlessSamplers[sampler];
    }

    if (bindlessSamplers.size() == GMaxBindlessSamplerCount)
    {
        VEX_LOG(
            Fatal,
            "Max number of different bindless samplers reached (2048). You must reduce the number of variations used.");
    }

    handle = rhi->GetDescriptorPool().CreateBindlessSampler(sampler);
    return handle;
}

SyncToken Graphics::Submit(CommandContext& ctx, Span<const SyncToken> dependencies)
{
    InlineVector tokens = Submit(std::span(&ctx, 1), dependencies);
    VEX_ASSERT(tokens.size() == 1);
    return tokens[0];
}

InlineVector<SyncToken, QueueTypes::Count> Graphics::Submit(Span<CommandContext> commandContexts,
                                                            Span<const SyncToken> dependencies)
{
    using namespace Graphics_Internal;

    for (const SyncToken& dependency : dependencies)
    {
        VEX_CHECK(dependency.IsValid(), "Submit dependencies must be valid sync tokens.");
    }

    // Collect and prepare all command contexts for submission.
    std::array<std::vector<NonNullPtr<RHICommandList>>, QueueTypes::Count> cmdListsPerQueue;
    for (auto& ctx : commandContexts)
    {
        PrepareCommandContextForSubmission(ctx);
        cmdListsPerQueue[ctx.GetQueue()].push_back(*ctx.cmdList);
    }

    InlineVector<SyncToken, QueueTypes::Count> tokens;
    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        const std::vector<NonNullPtr<RHICommandList>>& cmdLists = cmdListsPerQueue[i];
        if (cmdLists.empty())
        {
            continue;
        }
        const SyncToken token = rhi->Submit(static_cast<QueueType>(i), cmdLists, dependencies);
        commandPool->OnCommandListsSubmitted(cmdLists, token);
        tokens.push_back(token);
    }

    // Collect the temporary resources of all command contexts in this phase.
    std::vector<std::unique_ptr<RHIObject>> phaseTemporaryResources;
    for (auto& ctx : commandContexts)
    {
        const auto ctxToken = std::ranges::find(tokens, ctx.GetQueue(), &SyncToken::queueType);
        VEX_ASSERT(ctxToken != tokens.end(), "Missing submission token for the command context's queue.");
        for (const ReadbackSubmissionToken& readbackToken : ctx.readbackSubmissionTokens)
        {
            *readbackToken = *ctxToken;
        }
        queryPool->UpdateSyncTokens(*ctxToken, ctx.timestampQueries);
        ctx.timestampQueries.clear();

        ctx.uploadAllocator->OnSubmit(*ctxToken);

        for (const Buffer& buffer : ctx.temporaryBuffers)
        {
            if (!buffer.handle.IsValid())
                continue;
            AppendForDestruction(*bufferRegistry.ExtractElement(buffer.handle), phaseTemporaryResources);
        }
        for (const Texture& texture : ctx.temporaryTextures)
        {
            if (!texture.handle.IsValid())
                continue;
            AppendForDestruction(*textureRegistry.ExtractElement(texture.handle), phaseTemporaryResources);
        }
        for (const AccelerationStructure& as : ctx.temporaryAccelerationStructures)
        {
            if (!as.handle.IsValid())
                continue;
            AppendForDestruction(*accelerationStructureRegistry.ExtractElement(as.handle), phaseTemporaryResources);
        }
    }

    // Send them to be cleaned-up once the GPU has done executing.
    if (!phaseTemporaryResources.empty())
    {
        EnqueueCPUWork([resources = std::move(phaseTemporaryResources)]() mutable { DestroyInOrder(resources); },
                       tokens);
    }

    Cleanup();

    return tokens;
}

bool Graphics::IsTokenComplete(const SyncToken& token) const
{
    VEX_CHECK(token.IsValid(), "Cannot check the completion of an invalid sync token.");
    return rhi->IsTokenComplete(token);
}

bool Graphics::AreTokensComplete(Span<const SyncToken> tokens) const
{
    for (const auto& token : tokens)
    {
        if (!IsTokenComplete(token))
        {
            return false;
        }
    }
    return true;
}

void Graphics::WaitForTokenOnCPU(const SyncToken& syncToken)
{
    VEX_CHECK(syncToken.IsValid(), "Cannot wait on an invalid sync token.");
    rhi->WaitForTokenOnCPU(syncToken);

    Cleanup();
}

void Graphics::FlushGPU()
{
    VEX_LOG(Info, "Forcing a GPU flush...");

    rhi->FlushGPU();

    Cleanup();

    VEX_ASSERT(pendingCPUWork.empty(), "Should never have remaining CPU work after a flush and cleanup...");
}

void Graphics::SetUseVSync(bool useVSync)
{
    desc.swapChainDesc.useVSync = useVSync;
}

bool Graphics::GetUseVSync() const
{
    return desc.swapChainDesc.useVSync;
}

void Graphics::SetUseHDRIfSupported(bool newValue)
{
    desc.swapChainDesc.useHDRIfSupported = newValue;
}

bool Graphics::GetUseHDRIfSupported() const
{
    return desc.swapChainDesc.useHDRIfSupported;
}

void Graphics::SetPreferredHDRColorSpace(ColorSpace newValue)
{
    desc.swapChainDesc.preferredColorSpace = newValue;
}

ColorSpace Graphics::GetPreferredHDRColorSpace() const
{
    return desc.swapChainDesc.preferredColorSpace;
}

ColorSpace Graphics::GetCurrentHDRColorSpace() const
{
    return swapChain->GetCurrentColorSpace();
}

void Graphics::OnWindowResized(const u32 newWidth, const u32 newHeight)
{
    // Do not resize if any of the dimensions is 0, or if the resize gives us the same window size as we have
    // currently.
    if (newWidth == 0 || newHeight == 0 ||
        (newWidth == desc.platformWindow.width && newHeight == desc.platformWindow.height))
    {
        return;
    }

    FlushGPU();

    // Take advantage of the resize to cleanup no longer needed resources.
    Cleanup();

    // Recreate our swapchain.
    swapChain->RecreateSwapChain(newWidth, newHeight);
    RecreatePresentTextures();

    desc.platformWindow.width = newWidth;
    desc.platformWindow.height = newHeight;
}

Texture Graphics::GetCurrentPresentTexture()
{
    if (!desc.useSwapChain)
    {
        VEX_LOG(Fatal, "Your backend was created without swapchain support. Backbuffers were not created.");
    }
    return presentTextures[currentFrameIndex];
}

bool Graphics::IsRayTracingSupported() const
{
    return rhi->GetPhysicalDevice().IsFeatureSupported(Feature::RayTracing);
}

DeviceRuntimeSettings& Graphics::GetRuntimeSettings()
{
    return rhi->GetRuntimeSettings();
}

std::vector<PhysicalDeviceInfo> Graphics::GetSupportedDevices()
{
    return RHI::GetSupportedDevices();
}

std::expected<Query, QueryStatus> Graphics::GetTimestampValue(const QueryHandle handle)
{
    VEX_CHECK(handle != vex::GInvalidQueryHandle, "Query handle must be valid when getting timestamp value");
    return queryPool->GetQueryData(handle);
}

void Graphics::EnqueueCPUWork(CPUCallback&& callback, Span<const SyncToken> tokens)
{
    pendingCPUWork.emplace_back(std::move(callback), std::vector<SyncToken>{ tokens.begin(), tokens.end() });
}

std::array<SyncToken, QueueTypes::Count> Graphics::GetMostRecentSyncTokens() const
{
    return rhi->GetMostRecentSyncTokenPerQueue();
}

void Graphics::ExecuteCPUWork()
{
    std::erase_if(pendingCPUWork,
                  [this](PendingCPUWork& work)
                  {
                      if (AreTokensComplete(work.tokens))
                      {
                          work.callback();
                          return true;
                      }
                      return false;
                  });
}

void Graphics::PrepareCommandContextForSubmission(CommandContext& ctx)
{
    VEX_ASSERT(ctx.cmdList->IsOpen(), "Error on submit: attempting to submit an already closed command context...");
    VEX_CHECK(!ctx.currentRenderTargetState,
              "Error on submit: BeginRendering was called without calling EndRendering afterwards.");

    // Flush barriers before submitting.
    ctx.FlushBarriers();

    if (!ctx.timestampQueries.empty())
    {
        queryPool->FetchQueriesTimestamps(*ctx.cmdList, ctx.timestampQueries);
    }

    // We want to close a command list asap, to allow for driver optimizations.
    ctx.cmdList->Close();
#if VEX_TRACK_COMMAND_CONTEXT_COUNTS
    --openCommandContextCount;
#endif
}

void Graphics::Cleanup()
{
    // Flush all potential CPU work that was enqueued to the GPU timeline, this can include RHI resource cleanup.
    ExecuteCPUWork();
    // Reclaim all finished command lists.
    commandPool->ReclaimCommandLists();
    // Reclaim all finished upload pool pages.
    uploadPool->ReclaimPages();
}

RHITexture& Graphics::GetRHITexture(TextureHandle textureHandle)
{
    return *textureRegistry[textureHandle].resource;
}

RHIBuffer& Graphics::GetRHIBuffer(BufferHandle bufferHandle)
{
    return *bufferRegistry[bufferHandle].resource;
}

RHIAccelerationStructure& Graphics::GetRHIAccelerationStructure(AccelerationStructureHandle asHandle)
{
    return *accelerationStructureRegistry[asHandle].resource;
}

RHITextureView& Graphics::GetRHIView(TextureHandle textureHandle, const TextureViewDesc& viewDesc)
{
    auto& entry = textureRegistry[textureHandle];
    return Graphics_Internal::GetOrCreateView(*rhi, entry.views, *entry.resource, viewDesc);
}

RHIBufferView& Graphics::GetRHIView(BufferHandle bufferHandle, const BufferViewDesc& viewDesc)
{
    auto& [buffer, views] = bufferRegistry[bufferHandle];
    BufferViewDesc resolvedViewDesc = viewDesc;
    resolvedViewDesc.region = viewDesc.region.Resolve(buffer->GetDesc());
    return Graphics_Internal::GetOrCreateView(*rhi, views, *buffer, resolvedViewDesc);
}

RHIBufferView& Graphics::GetRHIView(AccelerationStructureHandle asHandle, const BufferViewDesc& viewDesc)
{
    auto& [accelerationStructure, views] = accelerationStructureRegistry[asHandle];
    VEX_CHECK(accelerationStructure->GetDesc().type == ASType::TopLevel,
              "Invalid shader view for acceleration structure \"{}\": Only a top level acceleration structure can be "
              "read from shaders.",
              accelerationStructure->GetDesc().name);
    VEX_CHECK(accelerationStructure->IsSetup(),
              "Invalid shader view for acceleration structure \"{}\": BuildTLAS must be called beforehand.",
              accelerationStructure->GetDesc().name);
    return Graphics_Internal::GetOrCreateView(*rhi, views, accelerationStructure->GetRHIBuffer(), viewDesc);
}

void Graphics::RecreatePresentTextures()
{
    if (!presentTextures.empty())
    {
        // Check if its even necessary to recreate the present textures.
        const auto& presentDesc = presentTextures[0].GetDesc();
        const auto& swapChainDesc = swapChain->GetBackBufferTextureDescription();
        if (presentDesc.format == swapChainDesc.format && presentDesc.width == swapChainDesc.width &&
            presentDesc.height == swapChainDesc.height)
        {
            return;
        }
    }

    // Clear current present textures.
    for (const Texture& tex : presentTextures)
    {
        DestroyTexture(tex);
    }

    // Create new present textures.
    presentTextures.resize(std::to_underlying(desc.swapChainDesc.frameBuffering));

    presentTokens.clear();
    presentTokens.resize(std::to_underlying(desc.swapChainDesc.frameBuffering));
    for (u8 presentTextureIndex = 0; presentTextureIndex < std::to_underlying(desc.swapChainDesc.frameBuffering);
         ++presentTextureIndex)
    {
        TextureDesc presentTextureDesc = swapChain->GetBackBufferTextureDescription();
        presentTextureDesc.name = std::format("PresentTexture_{}", presentTextureIndex);
        presentTextureDesc.clearValue = desc.presentTextureClearValue;
        // Allow for present texture to be used for all usage types.
        presentTextureDesc.usage =
            TextureUsage::ShaderRead | TextureUsage::ShaderReadWrite | TextureUsage::RenderTarget;
        presentTextures[presentTextureIndex] = CreateTexture(presentTextureDesc);
    }
}

} // namespace vex
