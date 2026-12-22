#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/DeviceSettings.h>
#include <Vex/Core/PhysicalDevice.h>
#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

struct BufferDesc;
struct TextureDesc;
struct SwapChainDesc;
struct SyncToken;
struct AccelerationStructureDesc;

struct CreateRHIDesc
{
    PlatformWindowHandle windowHandle;
    DeviceCreationSettings creation;
    DeviceRuntimeSettings runtime;
    std::optional<PhysicalDeviceInfo> specifiedDevice;
    std::vector<StaticTextureSampler> staticSamplers;
    u32 descriptorPoolSize = 65536;
};

class RHI : public RHIObject
{
public:
    RHI(const RHI&) = delete;
    RHI& operator=(const RHI&) = delete;
    RHI(RHI&&) = delete;
    RHI& operator=(RHI&&) = delete;
    ~RHI() override;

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

    void WaitForTokenOnCPU(const SyncToken& syncToken);
    bool IsTokenComplete(const SyncToken& syncToken) const;

    std::array<SyncToken, QueueTypes::Count> GetMostRecentSyncTokenPerQueue() const;

#pragma region API-Specific
    static std::unique_ptr<RHI> CreateBackend(const CreateRHIDesc& desc);
    static std::vector<PhysicalDeviceInfo> GetSupportedDevices();
    std::vector<std::unique_ptr<RHIPhysicalDevice>> EnumeratePhysicalDevices();

    void InitDevice(std::unique_ptr<RHIPhysicalDevice> selectedDevice);

    std::unique_ptr<RHISwapChain> CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow);

    std::unique_ptr<RHICommandList> CreateCommandList(QueueType queueType, std::string_view name);

    std::unique_ptr<RHIGraphicsPipelineState> CreateGraphicsPipelineState(const RHIGraphicsPipelineDesc& desc);
    std::unique_ptr<RHIComputePipelineState> CreateComputePipelineState(const RHIComputePipelineDesc& desc);
    std::unique_ptr<RHIRayTracingPipelineState> CreateRayTracingPipelineState(const RHIRayTracingPipelineDesc& desc);
    RHIAllocator& GetAllocator();
    RHIDescriptorPool& GetDescriptorPool();
    RHIResourceLayout& GetResourceLayout();

    std::unique_ptr<RHITexture> CreateTexture(const TextureDesc& desc);
    std::unique_ptr<RHIBuffer> CreateBuffer(const BufferDesc& desc);

    std::unique_ptr<RHITextureView> CreateView(RHITexture& texture, const TextureViewDesc& desc);
    std::unique_ptr<RHIBufferView> CreateView(RHIBuffer& buffer, const BufferViewDesc& desc);

    std::unique_ptr<RHITimestampQueryPool> CreateTimestampQueryPool();

    std::unique_ptr<RHIAccelerationStructure> CreateAS(const AccelerationStructureDesc& desc);

    // Executes the command lists in order, none of their work starts before the waits are done.
    // The returned token is complete once all of the command lists are done.
    SyncToken Submit(QueueType queue,
                     Span<const NonNullPtr<RHICommandList>> commandLists,
                     Span<const SyncToken> waits = {});

    void FlushGPU();
#pragma endregion

protected:
    explicit RHI(const CreateRHIDesc& desc);

    DeviceSettings settings;
    std::vector<StaticTextureSampler> staticSamplers;
    u32 descriptorPoolSize;

    std::unique_ptr<RHIPhysicalDevice> physicalDevice;
    std::array<std::unique_ptr<RHIFence>, QueueTypes::Count> fences;
};

std::unique_ptr<RHI> CreateRHI(const CreateRHIDesc& desc);
} // namespace vex
