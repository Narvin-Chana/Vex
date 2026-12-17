#pragma once

#include <Vex/RHI/DX12/DX12Headers.h>

#include <Vex/RHI/RHIBuffer.h>

namespace vex
{
struct BufferDesc;
struct BufferBinding;
} // namespace vex

namespace vex::dx12
{

class DX12Buffer final : public RHIBuffer
{
public:
    DX12Buffer(ComPtr<DX12Device>& device, RHIAllocator& allocator, const BufferDesc& desc);

    ID3D12Resource* GetNativeBuffer() const
    {
        return buffer.Get();
    }

    D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() const
    {
        return buffer->GetGPUVirtualAddress();
    }

    D3D12_VERTEX_BUFFER_VIEW GetVertexBufferView(const BufferViewDesc& view) const;
    D3D12_INDEX_BUFFER_VIEW GetIndexBufferView(const RHIIndexBufferView& view) const;

    ComPtr<DX12Device> device;
    ComPtr<ID3D12Resource> buffer;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIBuffer>
{
    using Type = dx12::DX12Buffer;
};
