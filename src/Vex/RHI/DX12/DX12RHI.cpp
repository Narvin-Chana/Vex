#include "DX12RHI.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>

#include <Vex/RHI/RHIImpl/RHIAllocator.h>
#include <Vex/RHI/RHIImpl/RHICommandPool.h>
#include <Vex/RHI/RHIImpl/RHIDescriptorPool.h>
#include <Vex/RHI/RHIImpl/RHIFence.h>
#include <Vex/RHI/RHIImpl/RHIPipelineState.h>
#include <Vex/RHI/RHIImpl/RHIResourceLayout.h>
#include <Vex/RHI/RHIImpl/RHISwapChain.h>
#include <Vex/RHI/RHIImpl/RHITimestampQueryPool.h>
#include <Vex/RHI/Synchronization.h>

#include <Vex/RHI/DX12/DX12AccelerationStructure.h>
#include <Vex/RHI/DX12/DX12Buffer.h>
#include <Vex/RHI/DX12/DX12Debug.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>
#include <Vex/RHI/DX12/DX12Texture.h>
#include <Vex/RHI/DX12/DXGIFactory.h>

namespace vex::dx12
{

namespace DX12RHI_Internal
{

static std::array<DX12Fence, QueueTypes::Count> CreateFences(ComPtr<DX12Device>& device)
{
    return { DX12Fence(device), DX12Fence(device), DX12Fence(device) };
}

static std::vector<std::unique_ptr<RHIPhysicalDevice>> EnumeratePhysicalDevices()
{
    DXGIFactory::InitializeDXGIFactory();

    u32 adapterIndex = 0;
    ComPtr<IDXGIAdapter4> adapter;

    std::vector<std::unique_ptr<RHIPhysicalDevice>> physicalDevices;
    while (DXGIFactory::dxgiFactory->EnumAdapterByGpuPreference(adapterIndex++,
                                                                DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE,
                                                                IID_PPV_ARGS(&adapter)) != DXGI_ERROR_NOT_FOUND)
    {
        ComPtr<ID3D12Device> device;
        if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(&device))))
        {
            // Make sure we can cast the device to our chosen dx12 device type.
            ComPtr<DX12Device> minVersionDevice;
            device.As(&minVersionDevice);
            if (!minVersionDevice)
            {
                continue;
            }
            if (auto physicalDevice = std::make_unique<DX12PhysicalDevice>(adapter, minVersionDevice);
                physicalDevice->SupportsMinimalRequirements())
            {
                physicalDevices.push_back(std::move(physicalDevice));
            }
        }
    }

    return physicalDevices;
}

} // namespace DX12RHI_Internal

DX12RHI::DX12RHI([[maybe_unused]] const PlatformWindowHandle& windowHandle,
                 bool enableGPUDebugLayer,
                 bool enableGPUBasedValidation)
    : enableGPUDebugLayer(enableGPUDebugLayer)
{
    if (HMODULE d3d12Module = GetModuleHandleA("D3D12Core.dll"))
    {
        char path[MAX_PATH];
        GetModuleFileNameA(d3d12Module, path, MAX_PATH);
        VEX_LOG(Info,
                "Using D3D12-SDK: {0}\n\tIf this path is in the project's target directory (and not in SYSTEM32), you "
                "are correctly using the D3D12-Agility-SDK!",
                std::string(path));
    }

    DXGIFactory::InitializeDXGIFactory();

    InitializeDebugLayer(enableGPUDebugLayer, enableGPUBasedValidation);
}

DX12RHI::~DX12RHI()
{
    // Must be done before removing the message callback.
    liveObjectsReporter.reset();

    CleanupDebugMessageCallback(ctx->device);
}

ComPtr<DX12Device>& DX12RHI::GetNativeDevice() const
{
    return ctx->device;
}

ComPtr<ID3D12CommandQueue>& DX12RHI::GetNativeQueue(QueueType queueType)
{
    return queues[queueType];
}

DX12RHI::LiveObjectsReporter::~LiveObjectsReporter()
{
#if VEX_DX12RHI_REPORT_LIVE_OBJECTS
    // Output all live (potentially leaked) objects to the debug console
    ComPtr<IDXGIDebug1> dxgiDebug = nullptr;
    chk << DXGIGetDebugInterface1(0, IID_PPV_ARGS(&dxgiDebug));
    chk << dxgiDebug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_ALL);
#endif
}

} // namespace vex::dx12

namespace vex
{

std::unique_ptr<RHI> RHI::CreateBackend(const CreateRHIDesc& desc)
{
    return std::make_unique<dx12::DX12RHI>(desc.windowHandle, desc.enableGPUDebugLayer, desc.enableGPUBasedValidation);
}

std::vector<std::unique_ptr<RHIPhysicalDevice>> RHI::EnumeratePhysicalDevices()
{
    return dx12::DX12RHI_Internal::EnumeratePhysicalDevices();
}

void RHI::InitDevice(std::unique_ptr<RHIPhysicalDevice> selectedDevice)
{
    physicalDevice = std::move(selectedDevice);

    auto& self = Impl();

    dx12::ComPtr<dx12::DX12Device> device = dx12::DXGIFactory::CreateDeviceStrict(
        physicalDevice->Impl().adapter.Get(),
        dx12::DX12PhysicalDevice::ConvertFeatureLevelToDX12FeatureLevel(physicalDevice->GetFeatureLevel()));
    VEX_ASSERT(device.Get(), "D3D12 device creation must succeed");

    self.ctx = std::make_unique<dx12::DX12GPUContext>(device, physicalDevice->Impl());

    if (self.enableGPUDebugLayer)
    {
        dx12::SetupDebugMessageCallback(device);
        self.liveObjectsReporter.emplace();
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc{ .Type = D3D12_COMMAND_LIST_TYPE_DIRECT,
                                       .Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH,
                                       .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                       .NodeMask = 0 };
        chk << device->CreateCommandQueue(&desc, IID_PPV_ARGS(&self.GetNativeQueue(QueueType::Graphics)));
#if !VEX_SHIPPING
        chk << self.GetNativeQueue(QueueType::Graphics)->SetName(L"CommandQueue: Graphics");
#endif
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc{ .Type = D3D12_COMMAND_LIST_TYPE_COMPUTE,
                                       .Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH,
                                       .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                       .NodeMask = 0 };
        chk << device->CreateCommandQueue(&desc, IID_PPV_ARGS(&self.GetNativeQueue(QueueType::Compute)));
#if !VEX_SHIPPING
        chk << self.GetNativeQueue(QueueType::Compute)->SetName(L"CommandQueue: Compute");
#endif
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc{ .Type = D3D12_COMMAND_LIST_TYPE_COPY,
                                       .Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH,
                                       .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                       .NodeMask = 0 };
        chk << device->CreateCommandQueue(&desc, IID_PPV_ARGS(&self.GetNativeQueue(QueueType::Copy)));
#if !VEX_SHIPPING
        chk << self.GetNativeQueue(QueueType::Copy)->SetName(L"CommandQueue: Copy");
#endif
    }

    self.fences = dx12::DX12RHI_Internal::CreateFences(device);
}

RHISwapChain RHI::CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow)
{
    auto& self = Impl();
    return dx12::DX12SwapChain(self.ctx, desc, self.GetNativeQueue(QueueType::Graphics), platformWindow);
}

RHICommandPool RHI::CreateCommandPool()
{
    return dx12::DX12CommandPool(*this, Impl().ctx);
}

RHIGraphicsPipelineState RHI::CreateGraphicsPipelineState(std::string name, const GraphicsPSOKey& key)
{
    return RHIGraphicsPipelineState{ Impl().ctx, std::move(name), key };
}

RHIComputePipelineState RHI::CreateComputePipelineState(std::string name, const ComputePSOKey& key)
{
    return RHIComputePipelineState{ Impl().ctx, std::move(name), key };
}

RHIRayTracingPipelineState RHI::CreateRayTracingPipelineState(std::string name, const RayTracingPSOKey& key)
{
    return RHIRayTracingPipelineState{ Impl().ctx, std::move(name), key };
}

RHIResourceLayout RHI::CreateResourceLayout([[maybe_unused]] RHIDescriptorPool& descriptorPool)
{
    return dx12::DX12ResourceLayout(Impl().ctx);
}

std::unique_ptr<RHITexture> RHI::CreateTexture(RHIAllocator& allocator, const TextureDesc& desc)
{
    return std::make_unique<dx12::DX12Texture>(Impl().ctx, allocator, desc);
}

std::unique_ptr<RHIBuffer> RHI::CreateBuffer(RHIAllocator& allocator, const BufferDesc& desc)
{
    return std::make_unique<dx12::DX12Buffer>(Impl().ctx, allocator, desc);
}

RHIDescriptorPool RHI::CreateDescriptorPool()
{
    return dx12::DX12DescriptorPool(Impl().ctx);
}

RHIAllocator RHI::CreateAllocator()
{
    return dx12::DX12Allocator(Impl().ctx);
}

RHITimestampQueryPool RHI::CreateTimestampQueryPool(RHIAllocator& allocator)
{
    return RHITimestampQueryPool{ *this, allocator };
}

std::unique_ptr<RHIAccelerationStructure> RHI::CreateAS(const AccelerationStructureDesc& desc)
{
    return std::make_unique<dx12::DX12AccelerationStructure>(Impl().ctx, desc);
}

void RHI::WaitForTokenOnCPU(const SyncToken& syncToken)
{
    auto& fence = (*Impl().fences)[syncToken.queueType];
    fence.WaitOnCPU(syncToken.value);
}

bool RHI::IsTokenComplete(const SyncToken& syncToken) const
{
    auto& fence = (*Impl().fences)[syncToken.queueType];
    return fence.GetValue() >= syncToken.value;
}

void RHI::WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor)
{
    auto& self = Impl();
    const auto& signalingFence = (*self.fences)[waitFor.queueType];

    // GPU-side wait: waitingQueue waits for waitFor.value on signalingQueue
    chk << self.GetNativeQueue(waitingQueue)->Wait(signalingFence.fence.Get(), waitFor.value);
}

std::array<SyncToken, QueueTypes::Count> RHI::GetMostRecentSyncTokenPerQueue() const
{
    auto& fences = Impl().fences;

    std::array<SyncToken, QueueTypes::Count> highestSyncTokens;

    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        highestSyncTokens[i] = { static_cast<QueueType>(i),
                                 ((*fences)[i].nextSignalValue != 0) * ((*fences)[i].nextSignalValue - 1) };
    }

    return highestSyncTokens;
}

std::vector<SyncToken> RHI::Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                   Span<const SyncToken> dependencies)
{
    auto& self = Impl();
    auto& queues = self.queues;
    auto& fences = self.fences;

    // Submit command lists
    std::array<std::vector<ID3D12CommandList*>, QueueTypes::Count> rawCommandListsPerQueue;
    std::array<std::vector<NonNullPtr<RHICommandList>>, QueueTypes::Count> commandListsPerQueue;
    for (NonNullPtr cmdList : commandLists)
    {
        rawCommandListsPerQueue[cmdList->GetQueue()].push_back(cmdList->GetNativeCommandList().Get());
        commandListsPerQueue[cmdList->GetQueue()].push_back(cmdList);
    }

    // Only the highest value per queue matters.
    std::array<u64, QueueTypes::Count> dependencyValues{};
    for (const SyncToken& dep : dependencies)
    {
        dependencyValues[dep.queueType] = std::max(dependencyValues[dep.queueType], dep.value);
    }

    std::vector<SyncToken> syncTokens;
    syncTokens.reserve(QueueTypes::Count);

    for (u32 i = 0; i < QueueTypes::Count; ++i)
    {
        const auto& rawCmdLists = rawCommandListsPerQueue[i];
        if (rawCmdLists.empty())
        {
            continue;
        }

        // Insert the gpu waits so that the dependencies are done before this command list starts.
        for (u32 signalingQueue = 0; signalingQueue < QueueTypes::Count; ++signalingQueue)
        {
            if (signalingQueue != i && dependencyValues[signalingQueue] != 0)
            {
                WaitForTokenOnGPU(static_cast<QueueType>(i),
                                  SyncToken{ .queueType = static_cast<QueueType>(signalingQueue),
                                             .value = dependencyValues[signalingQueue] });
            }
        }
        // Execute one by one, each context considers its textures unused when it starts, which DX12 only
        // allows if they were not used earlier in the same ExecuteCommandLists.
        // This means that multiple-submitted command lists on the same queue will not be able to overlap, which was
        // already the case previously since we insert barriers to return to the Common state after submission.
        for (ID3D12CommandList* rawCmdList : rawCmdLists)
        {
            queues[i]->ExecuteCommandLists(1, &rawCmdList);
        }

        // Signal N, and increment the queue fence.
        QueueType queueType = static_cast<QueueType>(i);
        auto& fence = (*fences)[queueType];
        u64 signalValue = fence.nextSignalValue++;
        chk << self.GetNativeQueue(queueType)->Signal(fence.fence.Get(), signalValue);

        SyncToken submitToken{ queueType, signalValue };
        syncTokens.push_back(submitToken);

        for (auto& cmdList : commandLists)
        {
            if (cmdList->GetQueue() == i)
            {
                cmdList->UpdateTimestampQueryTokens(submitToken);
            }
        }
    }

    return syncTokens;
}

void RHI::FlushGPU()
{
    auto& fences = Impl().fences;

    // Wait for all queues to complete their latest work (the most recently signaled values)
    for (u32 i = 0; i < QueueTypes::Count; ++i)
    {
        auto& fence = (*fences)[static_cast<QueueType>(i)];
        fence.WaitOnCPU((fence.nextSignalValue != 0) * (fence.nextSignalValue - 1));
    }
}

std::vector<PhysicalDeviceInfo> GetSupportedDevices()
{
    std::vector<std::unique_ptr<RHIPhysicalDevice>> devices = dx12::DX12RHI_Internal::EnumeratePhysicalDevices();

    std::vector<PhysicalDeviceInfo> infos(devices.size());
    std::ranges::transform(devices,
                           infos.begin(),
                           [](const std::unique_ptr<RHIPhysicalDevice>& device) { return device->info; });
    return infos;
}

void RHI::SetGPUScopedEventsEnabled(bool enabled)
{
    Impl().ctx->emitGPUScopedEvents = enabled;
}
} // namespace vex
