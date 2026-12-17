#pragma once

#include <Vex/RHI/RHIBuffer.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex
{
struct BufferDesc;
} // namespace vex

namespace vex::dx12
{

struct DX12GPUContext;

class DX12Buffer final : public RHIBuffer
{
public:
    DX12Buffer(NonNullPtr<DX12GPUContext> ctx, RHIAllocator& allocator, const BufferDesc& desc);

    ID3D12Resource* GetNativeBuffer() const
    {
        return buffer.Get();
    }

    D3D12_GPU_VIRTUAL_ADDRESS GetGPUVirtualAddress() const
    {
        return buffer->GetGPUVirtualAddress();
    }

    D3D12_VERTEX_BUFFER_VIEW GetVertexBufferView(const BufferViewDesc& view) const;
    D3D12_INDEX_BUFFER_VIEW GetIndexBufferView(const IndexBufferViewDesc& view) const;

    NonNullPtr<DX12GPUContext> ctx;
    ComPtr<ID3D12Resource> buffer;
};

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIBuffer>
{
    using Type = dx12::DX12Buffer;
};
