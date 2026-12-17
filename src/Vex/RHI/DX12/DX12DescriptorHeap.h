#pragma once

#include <format>

#include <Vex/Core/Platform/Platform.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/WString.h>
#include <VexMacros.h>

#include <Vex/RHI/DX12/DX12GPUContext.h>
#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{

enum class DX12HeapType : u8
{
    CBV_SRV_UAV = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
    SAMPLER = D3D12_DESCRIPTOR_HEAP_TYPE_SAMPLER,
    RTV = D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
    DSV = D3D12_DESCRIPTOR_HEAP_TYPE_DSV,
};

enum class DX12HeapFlags : u8
{
    NONE = D3D12_DESCRIPTOR_HEAP_FLAG_NONE,
    SHADER_VISIBLE = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE,
};

template <DX12HeapType Type, DX12HeapFlags Flags = DX12HeapFlags::NONE>
class DX12DescriptorHeap
{
public:
    DX12DescriptorHeap(NonNullPtr<DX12GPUContext> ctx, u32 heapSize, const std::string& heapName)
        : ctx{ ctx }
        , name{ heapName }
        , size{ heapSize }
    {
        // These are in this constructor because there is a small compilation speed gain when not directly in a
        // class (evaluated less frequently).
        static_assert(!(Type == DX12HeapType::RTV && Flags == DX12HeapFlags::SHADER_VISIBLE),
                      "Cannot have a shader visible RTV descriptor heap.");
        static_assert(!(Type == DX12HeapType::DSV && Flags == DX12HeapFlags::SHADER_VISIBLE),
                      "Cannot have a shader visible DSV descriptor heap.");

        descriptorByteSize =
            ctx->device->GetDescriptorHandleIncrementSize(static_cast<D3D12_DESCRIPTOR_HEAP_TYPE>(Type));

        heap = CreateHeap(ctx, size, name);
    }

    CD3DX12_CPU_DESCRIPTOR_HANDLE GetCPUDescriptorHandle(u32 index)
    {
        if constexpr (Flags == DX12HeapFlags::NONE)
        {
            if (index >= size)
            {
                Resize(size * 2);
            }
        }
        else
        {
            VEX_ASSERT(index < size, "Trying to access index outside of descriptor heap range.");
        }

        CD3DX12_CPU_DESCRIPTOR_HANDLE handle(heap->GetCPUDescriptorHandleForHeapStart(), index, descriptorByteSize);
        return handle;
    }

    CD3DX12_GPU_DESCRIPTOR_HANDLE GetGPUDescriptorHandle(u32 index) const
    {
        static_assert(Flags == DX12HeapFlags::SHADER_VISIBLE);
        VEX_ASSERT(index < size, "Trying to access index outside of descriptor heap range.");
        CD3DX12_GPU_DESCRIPTOR_HANDLE handle(heap->GetGPUDescriptorHandleForHeapStart(), index, descriptorByteSize);
        return handle;
    }

    ComPtr<ID3D12DescriptorHeap>& GetNativeDescriptorHeap()
    {
        return heap;
    }

private:
    static ComPtr<ID3D12DescriptorHeap> CreateHeap(NonNullPtr<DX12GPUContext> ctx, u32 size, const std::string& name)
    {
        ComPtr<ID3D12DescriptorHeap> heap;

        D3D12_DESCRIPTOR_HEAP_DESC heapDesc;
        heapDesc.NumDescriptors = size;
        heapDesc.Type = static_cast<D3D12_DESCRIPTOR_HEAP_TYPE>(Type);
        heapDesc.Flags = static_cast<D3D12_DESCRIPTOR_HEAP_FLAGS>(Flags);
        heapDesc.NodeMask = 0;
        chk << ctx->device->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&heap));

        if (ctx->settings->creation.enableNamedGPUResources)
        {
            chk << heap->SetName(PlatformUtil::StringToWString(std::format("DescriptorHeap: {} {} ({})",
                                                                           name,
                                                                           magic_enum::enum_name(Type),
                                                                           magic_enum::enum_name(Flags)))
                                     .c_str());
        }
        return heap;
    }

    // Resizing a GPU-Visible heap is not supported (avoids having to handle synchronization).
    void Resize(u32 newSize)
        requires(Flags == DX12HeapFlags::NONE)
    {
        // DescriptorHeaps cannot resize downwards.
        if (newSize <= size)
        {
            return;
        }

        ComPtr<ID3D12DescriptorHeap> newHeap = CreateHeap(ctx, newSize, name);
        ctx->device->CopyDescriptorsSimple(size,
                                           newHeap->GetCPUDescriptorHandleForHeapStart(),
                                           heap->GetCPUDescriptorHandleForHeapStart(),
                                           static_cast<D3D12_DESCRIPTOR_HEAP_TYPE>(Type));

        size = newSize;
        heap = newHeap;
    }

    NonNullPtr<DX12GPUContext> ctx;
    std::string name;

    // Number of descriptors able to be used in this heap.
    u32 size;
    // Byte size of one descriptor.
    u32 descriptorByteSize;
    ComPtr<ID3D12DescriptorHeap> heap;
};

} // namespace vex::dx12