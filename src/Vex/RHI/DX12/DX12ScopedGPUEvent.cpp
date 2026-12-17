#include "DX12ScopedGPUEvent.h"

#include <WinPixEventRuntime/pix3.h>

#include <Vex/RHI/DX12/DX12CommandList.h>

namespace vex::dx12
{

DX12ScopedGPUEvent::DX12ScopedGPUEvent(NonNullPtr<DX12CommandList> commandList,
                                       bool emit,
                                       const char* label,
                                       std::array<float, 3> color)
    : RHIScopedGPUEventBase(*commandList, label, color)
{
    emitMarker = emit;
    if (emitMarker)
    {
        PIXBeginEvent(commandList->GetNativeCommandList().Get(),
                      PIX_COLOR(static_cast<BYTE>(color[0] * 255.0f),
                                static_cast<BYTE>(color[1] * 255.0f),
                                static_cast<BYTE>(color[2] * 255.0f)),
                      label);
    }
}

DX12ScopedGPUEvent::~DX12ScopedGPUEvent()
{
    if (emitMarker)
    {
        PIXEndEvent(commandList->Impl().GetNativeCommandList().Get());
    }
}

} // namespace vex::dx12