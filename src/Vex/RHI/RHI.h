#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/DeviceSettings.h>
#include <Vex/Core/PhysicalDevice.h>
#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/NonNullPtr.h>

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
struct SyncToken;
struct AccelerationStructureDesc;

struct CreateRHIDesc
{
    PlatformWindowHandle windowHandle;
    DeviceCreationSettings creation;
    DeviceRuntimeSettings runtime;
    std::optional<PhysicalDeviceInfo> specifiedDevice;
};

class RHI : public RHIObject
{
public:
    RHI(const RHI&) = delete;
    RHI& operator=(const RHI&) = delete;
    RHI(RHI&&) = delete;
    RHI& operator=(RHI&&) = delete;
    ~RHI() override;

    static std::unique_ptr<RHI> CreateBackend(const CreateRHIDesc& desc);
    static std::vector<PhysicalDeviceInfo> GetSupportedDevices();
    std::vector<std::unique_ptr<RHIPhysicalDevice>> EnumeratePhysicalDevices();

    void InitDevice(std::unique_ptr<RHIPhysicalDevice> selectedDevice);

    const RHIPhysicalDevice& GetPhysicalDevice() const
    {
        return *physicalDevice;
    }

    const DeviceCreationSettings& GetCreationSettings() const
    {
        return settings.creation;
    }

    DeviceRuntimeSettings& GetRuntimeSettings()
    {
        return settings.runtime;
    }

    std::unique_ptr<RHISwapChain> CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow);

    std::unique_ptr<RHICommandPool> CreateCommandPool();

    std::unique_ptr<RHIGraphicsPipelineState> CreateGraphicsPipelineState(std::string name, const GraphicsPSOKey& key);
    std::unique_ptr<RHIComputePipelineState> CreateComputePipelineState(std::string name, const ComputePSOKey& key);
    std::unique_ptr<RHIRayTracingPipelineState> CreateRayTracingPipelineState(std::string name,
                                                                              const RayTracingPSOKey& key);
    std::unique_ptr<RHIResourceLayout> CreateResourceLayout(RHIDescriptorPool& descriptorPool,
                                                            Span<const StaticTextureSampler> staticSamplers);

    std::unique_ptr<RHITexture> CreateTexture(RHIAllocator& allocator, const TextureDesc& desc);
    std::unique_ptr<RHIBuffer> CreateBuffer(RHIAllocator& allocator, const BufferDesc& desc);

    std::unique_ptr<RHIDescriptorPool> CreateDescriptorPool();

    std::unique_ptr<RHIAllocator> CreateAllocator();

    std::unique_ptr<RHITimestampQueryPool> CreateTimestampQueryPool(RHIAllocator& allocator);

    std::unique_ptr<RHIAccelerationStructure> CreateAS(const AccelerationStructureDesc& desc);

    void WaitForTokenOnCPU(const SyncToken& syncToken);
    bool IsTokenComplete(const SyncToken& syncToken) const;
    void WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor);

    std::array<SyncToken, QueueTypes::Count> GetMostRecentSyncTokenPerQueue() const;

    std::vector<SyncToken> Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                  Span<const SyncToken> dependencies);

    void FlushGPU();

protected:
    explicit RHI(const CreateRHIDesc& desc);

    DeviceSettings settings;

    std::unique_ptr<RHIPhysicalDevice> physicalDevice;
    std::array<std::unique_ptr<RHIFence>, QueueTypes::Count> fences;
};

std::unique_ptr<RHI> CreateRHI(const CreateRHIDesc& desc);
} // namespace vex
