#pragma once

#include <array>
#include <optional>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIImpl/RHIFence.h>

namespace vex
{
struct PlatformWindowHandle;
}

// Enable to output live objects upon RHI deletion.
#ifndef VEX_DX12RHI_REPORT_LIVE_OBJECTS
#define VEX_DX12RHI_REPORT_LIVE_OBJECTS 0
#endif

namespace vex::dx12
{
class DX12RHI final : public RHIBase
{
public:
    DX12RHI(const PlatformWindowHandle& windowHandle, bool enableGPUDebugLayer, bool enableGPUBasedValidation);
    ~DX12RHI();

    static std::vector<std::unique_ptr<RHIPhysicalDevice>> EnumeratePhysicalDevices();

    virtual void Init() override;

    virtual RHISwapChain CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow) override;

    virtual RHICommandPool CreateCommandPool() override;

    virtual RHIGraphicsPipelineState CreateGraphicsPipelineState(std::string name, const GraphicsPSOKey& key) override;
    virtual RHIComputePipelineState CreateComputePipelineState(std::string name, const ComputePSOKey& key) override;
    virtual RHIRayTracingPipelineState CreateRayTracingPipelineState(std::string name,
                                                                     const RayTracingPSOKey& key) override;
    virtual RHIResourceLayout CreateResourceLayout(RHIDescriptorPool& descriptorPool) override;

    virtual std::unique_ptr<RHITexture> CreateTexture(RHIAllocator& allocator, const TextureDesc& desc) override;
    virtual std::unique_ptr<RHIBuffer> CreateBuffer(RHIAllocator& allocator, const BufferDesc& desc) override;

    virtual RHIDescriptorPool CreateDescriptorPool() override;

    virtual RHIAllocator CreateAllocator() override;

    virtual RHITimestampQueryPool CreateTimestampQueryPool(RHIAllocator& allocator) override;

    virtual std::unique_ptr<RHIAccelerationStructure> CreateAS(const AccelerationStructureDesc& desc) override;

    virtual void WaitForTokenOnCPU(const SyncToken& syncToken) override;
    virtual bool IsTokenComplete(const SyncToken& syncToken) const override;
    virtual void WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor) override;

    virtual std::array<SyncToken, QueueTypes::Count> GetMostRecentSyncTokenPerQueue() const override;

    virtual std::vector<SyncToken> Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                          Span<const SyncToken> dependencies) override;

    virtual void FlushGPU() override;

    ComPtr<DX12Device>& GetNativeDevice();
    ComPtr<ID3D12CommandQueue>& GetNativeQueue(QueueType queueType);

private:
    bool enableGPUDebugLayer = false;

    struct LiveObjectsReporter
    {
        ~LiveObjectsReporter();
    };
    std::optional<LiveObjectsReporter> liveObjectsReporter;

    ComPtr<DX12Device> device;

    std::array<ComPtr<ID3D12CommandQueue>, QueueTypes::Count> queues;
    std::optional<std::array<DX12Fence, QueueTypes::Count>> fences;

    friend class DX12SwapChain;
};

} // namespace vex::dx12