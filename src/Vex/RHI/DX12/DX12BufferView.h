#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIBufferView.h>

namespace vex::dx12
{

struct DX12GPUContext;
class DX12Buffer;

class DX12BufferView final : public RHIBufferView
{
public:
    DX12BufferView(NonNullPtr<DX12GPUContext> ctx, DX12Buffer& buffer, const BufferViewDesc& desc);
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIBufferView>
{
    using Type = dx12::DX12BufferView;
};
