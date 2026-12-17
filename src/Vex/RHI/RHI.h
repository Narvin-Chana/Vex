#pragma once

#include <array>
#include <memory>
#include <string>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/QueueType.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

struct BufferDesc;
struct TextureDesc;
struct GraphicsPSOKey;
struct ComputePSOKey;
struct RayTracingPSOKey;
struct SwapChainDesc;
struct PlatformWindow;
struct PlatformWindowHandle;
struct SyncToken;
struct AccelerationStructureDesc;

class RHI : public RHIObject
{
public:
    RHI(const RHI&) = delete;
    RHI& operator=(const RHI&) = delete;
    RHI(RHI&&) = delete;
    RHI& operator=(RHI&&) = delete;

    static std::vector<std::unique_ptr<RHIPhysicalDevice>> EnumeratePhysicalDevices();

    void Init();

    RHISwapChain CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow);

    RHICommandPool CreateCommandPool();

    RHIGraphicsPipelineState CreateGraphicsPipelineState(std::string name, const GraphicsPSOKey& key);
    RHIComputePipelineState CreateComputePipelineState(std::string name, const ComputePSOKey& key);
    RHIRayTracingPipelineState CreateRayTracingPipelineState(std::string name, const RayTracingPSOKey& key);
    RHIResourceLayout CreateResourceLayout(RHIDescriptorPool& descriptorPool);

    std::unique_ptr<RHITexture> CreateTexture(RHIAllocator& allocator, const TextureDesc& desc);
    std::unique_ptr<RHIBuffer> CreateBuffer(RHIAllocator& allocator, const BufferDesc& desc);

    RHIDescriptorPool CreateDescriptorPool();

    RHIAllocator CreateAllocator();

    RHITimestampQueryPool CreateTimestampQueryPool(RHIAllocator& allocator);

    std::unique_ptr<RHIAccelerationStructure> CreateAS(const AccelerationStructureDesc& desc);

    void WaitForTokenOnCPU(const SyncToken& syncToken);
    bool IsTokenComplete(const SyncToken& syncToken) const;
    void WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor);

    std::array<SyncToken, QueueTypes::Count> GetMostRecentSyncTokenPerQueue() const;

    std::vector<SyncToken> Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                  Span<const SyncToken> dependencies);

    void FlushGPU();

protected:
    RHI() = default;
};

std::unique_ptr<RHI> CreateRHI(const PlatformWindowHandle& windowHandle,
                               bool enableGPUDebugLayer,
                               bool enableGPUBasedValidation);

} // namespace vex
