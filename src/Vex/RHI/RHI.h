#pragma once

#include <memory>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/QueueType.h>
#include <Vex/RHI/RHIFwd.h>

namespace vex
{

struct BufferDesc;
struct TextureDesc;
struct GraphicsPSOKey;
struct ComputePSOKey;
struct RayTracingPSOKey;
struct SwapChainDesc;
struct PlatformWindow;
struct SyncToken;
struct AccelerationStructureDesc;

struct RHIBase
{
    virtual void Init() = 0;

    virtual RHISwapChain CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow) = 0;

    virtual RHICommandPool CreateCommandPool() = 0;

    virtual RHIGraphicsPipelineState CreateGraphicsPipelineState(std::string name, const GraphicsPSOKey& key) = 0;
    virtual RHIComputePipelineState CreateComputePipelineState(std::string name, const ComputePSOKey& key) = 0;
    virtual RHIRayTracingPipelineState CreateRayTracingPipelineState(std::string name, const RayTracingPSOKey& key) = 0;
    virtual RHIResourceLayout CreateResourceLayout(RHIDescriptorPool& descriptorPool) = 0;

    virtual std::unique_ptr<RHITexture> CreateTexture(RHIAllocator& allocator, const TextureDesc& desc) = 0;
    virtual std::unique_ptr<RHIBuffer> CreateBuffer(RHIAllocator& allocator, const BufferDesc& desc) = 0;

    virtual RHIDescriptorPool CreateDescriptorPool() = 0;

    virtual RHIAllocator CreateAllocator() = 0;

    virtual RHITimestampQueryPool CreateTimestampQueryPool(RHIAllocator& allocator) = 0;

    virtual std::unique_ptr<RHIAccelerationStructure> CreateAS(const AccelerationStructureDesc& desc) = 0;

    virtual void WaitForTokenOnCPU(const SyncToken& syncToken) = 0;
    virtual bool IsTokenComplete(const SyncToken& syncToken) const = 0;
    virtual void WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor) = 0;

    virtual std::array<SyncToken, QueueTypes::Count> GetMostRecentSyncTokenPerQueue() const = 0;

    virtual std::vector<SyncToken> Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                          Span<const SyncToken> dependencies) = 0;

    virtual void FlushGPU() = 0;
};

} // namespace vex