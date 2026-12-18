#include "DX12View.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/RHIDescriptorPool.h>

#include <Vex/RHI/DX12/DX12Buffer.h>
#include <Vex/RHI/DX12/DX12DescriptorPool.h>
#include <Vex/RHI/DX12/DX12Formats.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>
#include <Vex/RHI/DX12/DX12Texture.h>

namespace vex::dx12
{

namespace View_Internal
{

static D3D12_RENDER_TARGET_VIEW_DESC CreateRenderTargetViewDesc(const TextureDesc& textureDesc,
                                                                const TextureViewDesc& view,
                                                                DXGI_FORMAT format)
{
    D3D12_RENDER_TARGET_VIEW_DESC desc{ .Format = format };

    switch (view.viewType)
    {
    case TextureViewType::Texture2D:
        desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2D;
        desc.Texture2D = { .MipSlice = view.subresource.startMip, .PlaneSlice = 0 };
        break;
    case TextureViewType::Texture2DArray:
        desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE2DARRAY;
        desc.Texture2DArray = {
            .MipSlice = view.subresource.startMip,
            .FirstArraySlice = view.subresource.startSlice,
            .ArraySize = view.subresource.sliceCount,
            .PlaneSlice = 0,
        };
        break;
    case TextureViewType::Texture3D:
        desc.ViewDimension = D3D12_RTV_DIMENSION_TEXTURE3D;
        desc.Texture3D = {
            .MipSlice = view.subresource.startMip,
            .FirstWSlice = view.subresource.startSlice,
            .WSize = view.subresource.sliceCount,
        };
        break;
    case TextureViewType::TextureCube:
    case TextureViewType::TextureCubeArray:
    default:
        VEX_LOG(Fatal,
                "Unsupported texture dimension type for RTV creation: {} for resource \"{}\"",
                view.viewType,
                textureDesc.name);
    }

    return desc;
}

static D3D12_DEPTH_STENCIL_VIEW_DESC CreateDepthStencilViewDesc(const TextureViewDesc& view, DXGI_FORMAT format)
{
    // TODO: could eventually investigate setting the DepthRead / StencilRead flags for further optimization.
    D3D12_DEPTH_STENCIL_VIEW_DESC desc{ .Format = format };
    switch (view.viewType)
    {
    case TextureViewType::Texture2D:
        desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2D;
        desc.Texture2D = { .MipSlice = view.subresource.startMip };
        break;
    case TextureViewType::Texture2DArray:
        desc.ViewDimension = D3D12_DSV_DIMENSION_TEXTURE2DARRAY;
        desc.Texture2DArray = {
            .MipSlice = view.subresource.startMip,
            .FirstArraySlice = view.subresource.startSlice,
            .ArraySize = view.subresource.sliceCount,
        };
        break;
    default:
        VEX_LOG(Fatal, "Unsupported texture dimension type for DSV creation: {}", view.viewType);
    }
    return desc;
}

static D3D12_SHADER_RESOURCE_VIEW_DESC CreateShaderResourceViewDesc(const TextureDesc& textureDesc,
                                                                    const TextureViewDesc& view,
                                                                    DXGI_FORMAT format)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC desc{
        .Format = GetDX12FormatForShaderResourceViewFormat(format, view.subresource.GetSingleAspect(textureDesc)),
        .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
    };

    switch (view.viewType)
    {
    case TextureViewType::Texture2D:
        desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        VEX_ASSERT(view.subresource.startSlice == 0, "D3D12 Texture2D SRVs cannot address slices > 0.");
        desc.Texture2D = {
            .MostDetailedMip = view.subresource.startMip,
            .MipLevels = view.subresource.mipCount,
            .PlaneSlice = view.subresource.GetSingleAspect(textureDesc) == TextureAspect::Stencil ? 1u : 0u,
            .ResourceMinLODClamp = 0,
        };
        break;
    case TextureViewType::Texture2DArray:
        desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
        desc.Texture2DArray = {
            .MostDetailedMip = view.subresource.startMip,
            .MipLevels = view.subresource.mipCount,
            .FirstArraySlice = view.subresource.startSlice,
            .ArraySize = view.subresource.sliceCount,
            .PlaneSlice = view.subresource.GetSingleAspect(textureDesc) == TextureAspect::Stencil ? 1u : 0u,
            .ResourceMinLODClamp = 0,
        };
        break;
    case TextureViewType::TextureCube:
        desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBE;
        VEX_ASSERT(view.subresource.startSlice == 0, "D3D12 TextureCube SRVs cannot address cubes > 0.");
        desc.TextureCube = {
            .MostDetailedMip = view.subresource.startMip,
            .MipLevels = view.subresource.mipCount,
            .ResourceMinLODClamp = 0,
        };
        break;
    case TextureViewType::TextureCubeArray:
        desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURECUBEARRAY;
        desc.TextureCubeArray = {
            .MostDetailedMip = view.subresource.startMip,
            .MipLevels = view.subresource.mipCount,
            .First2DArrayFace = view.subresource.startSlice,
            .NumCubes = view.subresource.sliceCount / GTextureCubeFaceCount,
            .ResourceMinLODClamp = 0,
        };
        break;
    case TextureViewType::Texture3D:
        desc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
        desc.Texture3D = {
            .MostDetailedMip = view.subresource.startMip,
            .MipLevels = view.subresource.mipCount,
            .ResourceMinLODClamp = 0,
        };
        break;
    default:
        VEX_LOG(Fatal, "Unsupported texture dimension type for SRV creation: {}", view.viewType);
    }

    return desc;
}

static D3D12_UNORDERED_ACCESS_VIEW_DESC CreateUnorderedAccessViewDesc(const TextureViewDesc& view, DXGI_FORMAT format)
{
    D3D12_UNORDERED_ACCESS_VIEW_DESC desc{ .Format = GetNonSRGBEquivalentForSRGBCompatibleDX12Format(format) };

    switch (view.viewType)
    {
    case TextureViewType::Texture2D:
        desc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        VEX_ASSERT(view.subresource.startSlice == 0, "D3D12 Texture2D UAVs cannot address slices > 0.");
        // Write to first mip slice
        desc.Texture2D = {
            .MipSlice = view.subresource.startMip,
            .PlaneSlice = 0,
        };
        break;
    case TextureViewType::Texture2DArray:
        // UAVs for TextureCube and TextureCubeArray do not exist in D3D12, instead the user is expected to bind their
        // texture cube as a RWTexture2DArray.
        desc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2DARRAY;
        desc.Texture2DArray = {
            .MipSlice = view.subresource.startMip,
            .FirstArraySlice = view.subresource.startSlice,
            .ArraySize = view.subresource.sliceCount,
            .PlaneSlice = 0,
        };
        break;
    case TextureViewType::Texture3D:
        desc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE3D;
        desc.Texture3D = {
            .MipSlice = view.subresource.startMip,
            .FirstWSlice = 0,
            .WSize = UINT_MAX,
        };
        break;
    default:
        VEX_LOG(Fatal, "Unsupported texture dimension type for UAV creation: {}", view.viewType);
    }

    return desc;
}

} // namespace View_Internal

DX12View::DX12View(NonNullPtr<DX12GPUContext> ctx, DX12Texture& texture, const TextureViewDesc& desc)
{
    using namespace View_Internal;

    const TextureDesc& textureDesc = texture.GetDesc();
    VEX_ASSERT(textureDesc.usage & desc.usage,
               "The texture \"{}\" does not support the requested view usage.",
               textureDesc.name);

    const DXGI_FORMAT format = TextureViewToDXGIFormat(textureDesc, desc);
    ID3D12Resource* resource = texture.GetNativeTexture();

    switch (desc.usage)
    {
    case TextureUsage::RenderTarget:
    {
        rtvHeap.emplace(ctx, 1, textureDesc.name);
        const D3D12_RENDER_TARGET_VIEW_DESC rtvDesc = CreateRenderTargetViewDesc(textureDesc, desc, format);
        ctx->device->CreateRenderTargetView(resource, &rtvDesc, rtvHeap->GetCPUDescriptorHandle(0));
        break;
    }
    case TextureUsage::DepthStencil:
    {
        dsvHeap.emplace(ctx, 1, textureDesc.name);
        const D3D12_DEPTH_STENCIL_VIEW_DESC dsvDesc = CreateDepthStencilViewDesc(desc, format);
        ctx->device->CreateDepthStencilView(resource, &dsvDesc, dsvHeap->GetCPUDescriptorHandle(0));
        break;
    }
    case TextureUsage::ShaderRead:
    {
        AllocateBindlessHandle(*ctx->descriptorPool);
        const D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = CreateShaderResourceViewDesc(textureDesc, desc, format);
        ctx->device->CreateShaderResourceView(resource,
                                              &srvDesc,
                                              ctx->descriptorPool->Impl().GetCPUDescriptor(bindlessHandle));
        break;
    }
    case TextureUsage::ShaderReadWrite:
    {
        AllocateBindlessHandle(*ctx->descriptorPool);
        const D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = CreateUnorderedAccessViewDesc(desc, format);
        ctx->device->CreateUnorderedAccessView(resource,
                                               nullptr,
                                               &uavDesc,
                                               ctx->descriptorPool->Impl().GetCPUDescriptor(bindlessHandle));
        break;
    }
    default:
        VEX_LOG(Fatal, "Unsupported view usage for texture \"{}\".", textureDesc.name);
    }
}

DX12View::DX12View(NonNullPtr<DX12GPUContext> ctx, DX12Buffer& buffer, const BufferViewDesc& desc)
{
    auto& device = ctx->device;
    AllocateBindlessHandle(*ctx->descriptorPool);

    BufferBindingUsage usage = desc.usage;
    const bool isCBV = usage == BufferBindingUsage::UniformBuffer;
    const bool isSRV = usage == BufferBindingUsage::StructuredBuffer || usage == BufferBindingUsage::ByteAddressBuffer;
    const bool isUAV =
        usage == BufferBindingUsage::RWStructuredBuffer || usage == BufferBindingUsage::RWByteAddressBuffer;
    const bool isAccelerationStructure = desc.isAccelerationStructure;

    VEX_ASSERT(isSRV || isUAV || isCBV || isAccelerationStructure,
               "The bindless view requested for buffer '{}' must be either of type SRV, CBV, UAV or the underlying "
               "buffer should be an Acceleration Structure.",
               buffer.GetDesc().name);

    auto cpuHandle = ctx->descriptorPool->Impl().GetCPUDescriptor(bindlessHandle);

    if (isCBV)
    {
        VEX_CHECK(ByteUtil::IsAligned<u64>(desc.region.byteOffset, D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT),
                  "DX12 requires that constant buffer locations be aligned to 256. If you want more precise offsets, "
                  "use a raw ByteAddressBuffer to access your resource!");
        D3D12_CONSTANT_BUFFER_VIEW_DESC cbvDesc{};
        cbvDesc.BufferLocation = buffer.buffer->GetGPUVirtualAddress() + desc.region.byteOffset;
        cbvDesc.SizeInBytes = ByteUtil::AlignUp<u64>(desc.region.GetByteSize(buffer.GetDesc()),
                                                     D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        device->CreateConstantBufferView(&cbvDesc, cpuHandle);
    }
    else if (isSRV)
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};

        switch (usage)
        {
        case BufferBindingUsage::StructuredBuffer:
            srvDesc.Format = DXGI_FORMAT_UNKNOWN;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Buffer.FirstElement = desc.GetFirstElement();
            srvDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            srvDesc.Buffer.StructureByteStride = desc.strideByteSize;
            srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_NONE;
            break;
        case BufferBindingUsage::ByteAddressBuffer:
            srvDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
            srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
            srvDesc.Buffer.FirstElement = desc.GetFirstElement();
            srvDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            srvDesc.Buffer.StructureByteStride = 0;
            srvDesc.Buffer.Flags = D3D12_BUFFER_SRV_FLAG_RAW;
            break;
        default:
            break;
        }

        device->CreateShaderResourceView(buffer.buffer.Get(), &srvDesc, cpuHandle);
    }
    else if (isAccelerationStructure)
    {
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{
            .Format = DXGI_FORMAT_UNKNOWN,
            .ViewDimension = D3D12_SRV_DIMENSION_RAYTRACING_ACCELERATION_STRUCTURE,
            .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING,
            .RaytracingAccelerationStructure = { .Location = buffer.GetGPUVirtualAddress() },
        };
        device->CreateShaderResourceView(nullptr, &srvDesc, cpuHandle);
    }
    else // if (isUAVView)
    {
        D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{};

        switch (usage)
        {
        case BufferBindingUsage::RWStructuredBuffer:
            uavDesc.Format = DXGI_FORMAT_UNKNOWN;
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
            uavDesc.Buffer.FirstElement = desc.GetFirstElement();
            uavDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            uavDesc.Buffer.StructureByteStride = desc.strideByteSize;
            uavDesc.Buffer.CounterOffsetInBytes = 0;
            uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_NONE;
            break;
        case BufferBindingUsage::RWByteAddressBuffer:
            uavDesc.Format = DXGI_FORMAT_R32_TYPELESS;
            uavDesc.ViewDimension = D3D12_UAV_DIMENSION_BUFFER;
            uavDesc.Buffer.FirstElement = desc.GetFirstElement();
            uavDesc.Buffer.NumElements = desc.GetElementCount(buffer.GetDesc());
            uavDesc.Buffer.StructureByteStride = 0;
            uavDesc.Buffer.CounterOffsetInBytes = 0;
            uavDesc.Buffer.Flags = D3D12_BUFFER_UAV_FLAG_RAW;
            break;
        default:
            break;
        }

        device->CreateUnorderedAccessView(buffer.buffer.Get(), nullptr, &uavDesc, cpuHandle);
    }
}

CD3DX12_CPU_DESCRIPTOR_HANDLE DX12View::GetCPUDescriptor()
{
    VEX_ASSERT(rtvHeap || dsvHeap, "Only render target and depth stencil views have a CPU descriptor.");
    return rtvHeap ? rtvHeap->GetCPUDescriptorHandle(0) : dsvHeap->GetCPUDescriptorHandle(0);
}

} // namespace vex::dx12
