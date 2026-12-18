#include "DX12Texture.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/MagicEnum.h>
#include <Vex/Core/Utility/WString.h>

#include <Vex/RHI/DX12/DX12Allocator.h>
#include <Vex/RHI/DX12/DX12Formats.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>

namespace vex::dx12
{

DXGI_FORMAT TextureViewToDXGIFormat(const TextureDesc& desc, const TextureViewDesc& view)
{
    DXGI_FORMAT dxgiFormat = TextureFormatToDXGI(desc.format, view.isSRGB);
    return view.usage == TextureUsage::ShaderRead &&
                   (desc.usage & TextureUsage::DepthStencil && desc.usage & TextureUsage::ShaderRead)
               ? GetTypelessFormatForDepthStencilCompatibleDX12Format(dxgiFormat)
               : dxgiFormat;
}

DX12Texture::DX12Texture(NonNullPtr<DX12GPUContext> ctx, RHIAllocator& allocator, const TextureDesc& desc)
    : RHITexture(allocator)
    , ctx(ctx)
    , texture(nullptr)
{
    this->desc = desc;

    CD3DX12_RESOURCE_DESC1 texDesc;
    switch (desc.type)
    {
    case TextureType::TextureCube:
    case TextureType::Texture2D:
    {
        texDesc = CD3DX12_RESOURCE_DESC1::Tex2D(TextureFormatToDXGI(desc.format, false),
                                                desc.width,
                                                desc.height,
                                                desc.GetSliceCount(),
                                                desc.mips);
        break;
    }
    case TextureType::Texture3D:
        texDesc = CD3DX12_RESOURCE_DESC1::Tex3D(TextureFormatToDXGI(desc.format, false),
                                                desc.width,
                                                desc.height,
                                                desc.depthOrSliceCount,
                                                desc.mips);
        break;
    default:
        VEX_LOG(Fatal, "Unsupported texture dimension type for texture creation: {}", desc.type);
    }

    bool useFastTextureClear = false;

    if (desc.usage & TextureUsage::RenderTarget)
    {
        texDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        useFastTextureClear = true;
    }
    if (desc.usage & TextureUsage::ShaderReadWrite)
    {
        texDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
    }
    if (desc.usage & TextureUsage::DepthStencil)
    {
        if (!(desc.usage & TextureUsage::ShaderRead))
        {
            texDesc.Flags |= D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE;
        }

        texDesc.Flags |= D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
        useFastTextureClear = true;
    }

    D3D12_CLEAR_VALUE clearValue{ .Format = texDesc.Format };
    std::memcpy(clearValue.Color, desc.clearValue.color.data(), sizeof(float) * 4);
    clearValue.DepthStencil = { .Depth = desc.clearValue.depth, .Stencil = desc.clearValue.stencil };

    static const D3D12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);

    // In order to allow for a depth stencil texture to be read as an SRV, it must have the equivalent typeless format
    // (converted to the equivalent typed/D_ format for the actual view).
    if (desc.usage & TextureUsage::DepthStencil && desc.usage & TextureUsage::ShaderRead)
    {
        texDesc.Format = GetTypelessFormatForDepthStencilCompatibleDX12Format(texDesc.Format);
    }
    // For SRGB handling in DX12, the texture should have a typeless format.
    // We then decide when creating the SRV/RTV if we want automatic SRGB conversions or not (via the SRV/RTV's format).
    else if (FormatUtil::HasSRGBEquivalent(desc.format))
    {
        texDesc.Format = GetTypelessFormatForSRGBCompatibleDX12Format(texDesc.Format);
    }

    // Use tight alignment if available to reduce alignment padding costs.
    if (VEX_USE_CUSTOM_RESOURCE_ALLOCATOR && ctx->physicalDevice->SupportsTightAlignment())
    {
        texDesc.Flags |= D3D12_RESOURCE_FLAG_USE_TIGHT_ALIGNMENT;
    }

#if VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    allocation = allocator.Impl().AllocateResource(texture,
                                                   texDesc,
                                                   desc.memoryLocality,
                                                   0,
                                                   D3D12_BARRIER_LAYOUT_UNDEFINED,
                                                   useFastTextureClear ? std::optional(clearValue) : std::nullopt);
#else
    chk << ctx->device->CreateCommittedResource3(&heapProps,
                                                 D3D12_HEAP_FLAG_NONE,
                                                 &texDesc,
                                                 D3D12_BARRIER_LAYOUT_UNDEFINED,
                                                 useFastTextureClear ? &clearValue : nullptr,
                                                 nullptr,
                                                 0,
                                                 nullptr,
                                                 IID_PPV_ARGS(&texture));
#endif

    if (ctx->settings->creation.enableNamedGPUResources)
    {
        chk << texture->SetName(
            PlatformUtil::StringToWString(std::format("{}: {}", magic_enum::enum_name(desc.type), desc.name)).data());
    }
}

DX12Texture::DX12Texture(NonNullPtr<DX12GPUContext> ctx, std::string name, ComPtr<ID3D12Resource> nativeTex)
    : ctx(ctx)
    , texture(std::move(nativeTex))
{
    VEX_ASSERT(texture, "The texture passed in should be defined!");
    desc.name = std::move(name);

    D3D12_RESOURCE_DESC nativeDesc = texture->GetDesc();
    if (nativeDesc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE2D)
    {
        // Array size of 6 and TEXTURE2D resource dimension means we suppose the texture is a cubemap.
        if (nativeDesc.DepthOrArraySize == GTextureCubeFaceCount)
        {
            desc.type = TextureType::TextureCube;
        }
        else
        {
            desc.type = TextureType::Texture2D;
        }
    }
    else if (nativeDesc.Dimension == D3D12_RESOURCE_DIMENSION_TEXTURE3D)
    {
        desc.type = TextureType::Texture3D;
    }
    else
    {
        VEX_LOG(Fatal, "Vex DX12 RHI does not support 1D textures.");
    }
    desc.width = static_cast<u32>(nativeDesc.Width);
    desc.height = nativeDesc.Height;
    desc.depthOrSliceCount = static_cast<u32>(nativeDesc.DepthOrArraySize);
    desc.mips = nativeDesc.MipLevels;
    desc.format = DXGIToTextureFormat(nativeDesc.Format);
    desc.usage = TextureUsage::None;
    if (!(nativeDesc.Flags & D3D12_RESOURCE_FLAG_DENY_SHADER_RESOURCE))
    {
        desc.usage |= TextureUsage::ShaderRead;
    }
    if (nativeDesc.Flags & D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET)
    {
        desc.usage |= TextureUsage::RenderTarget;
    }
    if (nativeDesc.Flags & D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS)
    {
        desc.usage |= TextureUsage::ShaderReadWrite;
    }
    if (nativeDesc.Flags & D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL)
    {
        desc.usage |= TextureUsage::DepthStencil;
    }

    if (ctx->settings->creation.enableNamedGPUResources)
    {
        chk << texture->SetName(
            PlatformUtil::StringToWString(std::format("{}: {}", magic_enum::enum_name(desc.type), desc.name)).data());
    }
}

} // namespace vex::dx12
