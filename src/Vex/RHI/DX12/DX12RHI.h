#pragma once

#include <array>
#include <optional>

#include <Vex/RHI/RHI.h>
#include <Vex/RHI/RHIFwd.h>

#include <Vex/RHI/DX12/DX12Fence.h>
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
    explicit DX12RHI(const CreateRHIDesc& desc);
    ~DX12RHI();

    ComPtr<DX12Device>& GetNativeDevice() const;
    ComPtr<ID3D12CommandQueue>& GetNativeQueue(QueueType queueType);
    RHIFence& GetFence(QueueType queueType)
    {
        return *fences[queueType];
    }

    struct LiveObjectsReporter
    {
        ~LiveObjectsReporter();
    };
    std::optional<LiveObjectsReporter> liveObjectsReporter;

    std::unique_ptr<DX12GPUContext> ctx;

    std::array<ComPtr<ID3D12CommandQueue>, QueueTypes::Count> queues;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHI>
{
    using Type = dx12::DX12RHI;
};
