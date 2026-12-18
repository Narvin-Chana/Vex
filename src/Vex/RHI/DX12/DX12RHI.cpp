#include "DX12RHI.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Utility/WString.h>

#include <Vex/RHI/DX12/DX12AccelerationStructure.h>
#include <Vex/RHI/DX12/DX12Allocator.h>
#include <Vex/RHI/DX12/DX12Buffer.h>
#include <Vex/RHI/DX12/DX12CommandList.h>
#include <Vex/RHI/DX12/DX12Debug.h>
#include <Vex/RHI/DX12/DX12DescriptorPool.h>
#include <Vex/RHI/DX12/DX12Fence.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>
#include <Vex/RHI/DX12/DX12PipelineState.h>
#include <Vex/RHI/DX12/DX12ResourceLayout.h>
#include <Vex/RHI/DX12/DX12SwapChain.h>
#include <Vex/RHI/DX12/DX12Texture.h>
#include <Vex/RHI/DX12/DX12TimestampQueryPool.h>
#include <Vex/RHI/DX12/DX12View.h>
#include <Vex/RHI/DX12/DXGIFactory.h>

namespace vex::dx12
{

namespace DX12RHI_Internal
{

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

DX12RHI::DX12RHI(const CreateRHIDesc& desc)
    : RHI(desc)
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

    InitializeDebugLayer(desc.creation.enableGPUDebugLayer, desc.creation.enableGPUBasedValidation);
}

DX12RHI::~DX12RHI()
{
    // Must be done before removing the message callback.
    liveObjectsReporter.reset();

    for (std::unique_ptr<RHIFence>& fence : fences)
    {
        fence.reset();
    }

    if (ctx)
    {
        CleanupDebugMessageCallback(ctx->device);
    }
}

const ComPtr<DX12Device>& DX12RHI::GetNativeDevice() const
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
    return std::make_unique<dx12::DX12RHI>(desc);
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

    self.ctx = std::make_unique<dx12::DX12GPUContext>(device, physicalDevice->Impl(), settings);

    if (settings.creation.enableGPUDebugLayer)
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
        if (settings.creation.enableNamedGPUResources)
        {
            chk << self.GetNativeQueue(QueueType::Graphics)->SetName(L"CommandQueue: Graphics");
        }
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc{ .Type = D3D12_COMMAND_LIST_TYPE_COMPUTE,
                                       .Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH,
                                       .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                       .NodeMask = 0 };
        chk << device->CreateCommandQueue(&desc, IID_PPV_ARGS(&self.GetNativeQueue(QueueType::Compute)));
        if (settings.creation.enableNamedGPUResources)
        {
            chk << self.GetNativeQueue(QueueType::Compute)->SetName(L"CommandQueue: Compute");
        }
    }

    {
        D3D12_COMMAND_QUEUE_DESC desc{ .Type = D3D12_COMMAND_LIST_TYPE_COPY,
                                       .Priority = D3D12_COMMAND_QUEUE_PRIORITY_HIGH,
                                       .Flags = D3D12_COMMAND_QUEUE_FLAG_NONE,
                                       .NodeMask = 0 };
        chk << device->CreateCommandQueue(&desc, IID_PPV_ARGS(&self.GetNativeQueue(QueueType::Copy)));
        if (settings.creation.enableNamedGPUResources)
        {
            chk << self.GetNativeQueue(QueueType::Copy)->SetName(L"CommandQueue: Copy");
        }
    }

    for (std::unique_ptr<RHIFence>& fence : fences)
    {
        fence = std::make_unique<dx12::DX12Fence>(device);
    }

    self.ctx->allocator = std::make_unique<dx12::DX12Allocator>(self.ctx);
    self.ctx->descriptorPool = std::make_unique<dx12::DX12DescriptorPool>(self.ctx, descriptorPoolSize);
    self.ctx->resourceLayout = std::make_unique<dx12::DX12ResourceLayout>(self.ctx, staticSamplers);
}

std::unique_ptr<RHISwapChain> RHI::CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow)
{
    auto& self = Impl();
    return std::make_unique<dx12::DX12SwapChain>(self.ctx,
                                                 desc,
                                                 self.GetNativeQueue(QueueType::Graphics),
                                                 platformWindow);
}

std::unique_ptr<RHICommandList> RHI::CreateCommandList(QueueType queueType, std::string_view name)
{
    auto& self = Impl();
    auto commandList = std::make_unique<dx12::DX12CommandList>(self.ctx, queueType);
    if (settings.creation.enableNamedGPUResources)
    {
        chk << commandList->GetNativeCommandList()->SetName(PlatformUtil::StringToWString(std::string(name)).c_str());
    }
    return commandList;
}

std::unique_ptr<RHIGraphicsPipelineState> RHI::CreateGraphicsPipelineState(const RHIGraphicsPipelineDesc& desc)
{
    return std::make_unique<dx12::DX12GraphicsPipelineState>(Impl().ctx, desc);
}

std::unique_ptr<RHIComputePipelineState> RHI::CreateComputePipelineState(const RHIComputePipelineDesc& desc)
{
    return std::make_unique<dx12::DX12ComputePipelineState>(Impl().ctx, desc);
}

std::unique_ptr<RHIRayTracingPipelineState> RHI::CreateRayTracingPipelineState(const RHIRayTracingPipelineDesc& desc)
{
    return std::make_unique<dx12::DX12RayTracingPipelineState>(Impl().ctx, desc);
}

RHIAllocator& RHI::GetAllocator()
{
    return *Impl().ctx->allocator;
}

RHIDescriptorPool& RHI::GetDescriptorPool()
{
    return *Impl().ctx->descriptorPool;
}

RHIResourceLayout& RHI::GetResourceLayout()
{
    return *Impl().ctx->resourceLayout;
}

std::unique_ptr<RHITexture> RHI::CreateTexture(const TextureDesc& desc)
{
    auto& self = Impl();
    return std::make_unique<dx12::DX12Texture>(self.ctx, *self.ctx->allocator, desc);
}

std::unique_ptr<RHIBuffer> RHI::CreateBuffer(const BufferDesc& desc)
{
    auto& self = Impl();
    return std::make_unique<dx12::DX12Buffer>(self.ctx, *self.ctx->allocator, desc);
}

std::unique_ptr<RHIView> RHI::CreateView(RHITexture& texture, const TextureViewDesc& desc)
{
    return std::make_unique<dx12::DX12View>(Impl().ctx, texture.Impl(), desc);
}

std::unique_ptr<RHIView> RHI::CreateView(RHIBuffer& buffer, const BufferViewDesc& desc)
{
    return std::make_unique<dx12::DX12View>(Impl().ctx, buffer.Impl(), desc);
}

std::unique_ptr<RHITimestampQueryPool> RHI::CreateTimestampQueryPool()
{
    return std::make_unique<dx12::DX12TimestampQueryPool>(*this, *Impl().ctx->allocator);
}

std::unique_ptr<RHIAccelerationStructure> RHI::CreateAS(const AccelerationStructureDesc& desc)
{
    return std::make_unique<dx12::DX12AccelerationStructure>(Impl().ctx, desc);
}

void RHI::WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor)
{
    auto& self = Impl();
    const auto& signalingFence = *fences[waitFor.queueType];

    // GPU-side wait: waitingQueue waits for waitFor.value on signalingQueue
    chk << self.GetNativeQueue(waitingQueue)->Wait(signalingFence.Impl().fence.Get(), waitFor.value);
}

std::vector<SyncToken> RHI::Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                   Span<const SyncToken> dependencies)
{
    auto& self = Impl();

    // Submit command lists
    std::array<std::vector<ID3D12CommandList*>, QueueTypes::Count> rawCommandListsPerQueue;
    for (NonNullPtr cmdList : commandLists)
    {
        rawCommandListsPerQueue[cmdList->GetQueue()].push_back(cmdList->Impl().GetNativeCommandList().Get());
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
            self.queues[i]->ExecuteCommandLists(1, &rawCmdList);
        }

        // Signal N, and increment the queue fence.
        QueueType queueType = static_cast<QueueType>(i);
        auto& fence = *fences[queueType];
        u64 signalValue = fence.nextSignalValue++;
        chk << self.GetNativeQueue(queueType)->Signal(fence.Impl().fence.Get(), signalValue);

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
    // Wait for all queues to complete their latest work (the most recently signaled values)
    for (u32 i = 0; i < QueueTypes::Count; ++i)
    {
        auto& fence = *fences[static_cast<QueueType>(i)];
        fence.WaitOnCPU((fence.nextSignalValue != 0) * (fence.nextSignalValue - 1));
    }
}

std::vector<PhysicalDeviceInfo> RHI::GetSupportedDevices()
{
    std::vector<std::unique_ptr<RHIPhysicalDevice>> devices = dx12::DX12RHI_Internal::EnumeratePhysicalDevices();

    std::vector<PhysicalDeviceInfo> infos(devices.size());
    std::ranges::transform(devices,
                           infos.begin(),
                           [](const std::unique_ptr<RHIPhysicalDevice>& device) { return device->info; });
    return infos;
}

} // namespace vex
