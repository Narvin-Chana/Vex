#pragma once

#include <array>
#include <optional>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIImpl/RHIFence.h>

#include <Vex/RHI/DX12/DX12GPUContext.h>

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
class DX12RHI final : public RHI
{
public:
    DX12RHI(const PlatformWindowHandle& windowHandle, bool enableGPUDebugLayer, bool enableGPUBasedValidation);
    ~DX12RHI();

    ComPtr<DX12Device>& GetNativeDevice() const;
    ComPtr<ID3D12CommandQueue>& GetNativeQueue(QueueType queueType);

    struct LiveObjectsReporter
    {
        ~LiveObjectsReporter();
    };
    std::optional<LiveObjectsReporter> liveObjectsReporter;

    bool enableGPUDebugLayer = false;

    std::unique_ptr<DX12GPUContext> ctx;

    std::array<ComPtr<ID3D12CommandQueue>, QueueTypes::Count> queues;
    std::optional<std::array<DX12Fence, QueueTypes::Count>> fences;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHI>
{
    using Type = dx12::DX12RHI;
};
