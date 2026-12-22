#pragma once

#include <string_view>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/MaybeUninitialized.h>

#include <Vex/RHI/RHIBuffer.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

struct DX12ShaderTable
{
    DX12ShaderTable(NonNullPtr<DX12GPUContext> ctx,
                    std::string_view name,
                    RHIAllocator& allocator,
                    Span<void*> shaderIdentifiers);

    D3D12_GPU_VIRTUAL_ADDRESS_RANGE_AND_STRIDE GetVirtualAddressRangeAndStride(u32 offset) const;
    D3D12_GPU_VIRTUAL_ADDRESS_RANGE GetVirtualAddressRange(u32 offset) const;

    std::unique_ptr<RHIBuffer> buffer;
    u32 recordStride = 0;
};

} // namespace vex::dx12