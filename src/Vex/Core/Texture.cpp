#include "Texture.h"

#include <algorithm>
#include <bit>
#include <cmath>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/ByteUtils.h>
#include <Vex/Core/Utility/Formattable.h>
#include <VexMacros.h>

namespace vex
{

namespace Texture_Internal
{

static TextureViewType GetDefaultViewType(const TextureDesc& desc, const TextureSubresource& sub, TextureUsage usage)
{
    const bool isArrayTexture = desc.depthOrSliceCount > 1; // For cubes: more than one cube.
    switch (desc.type)
    {
    case TextureType::Texture2D:
        return isArrayTexture ? TextureViewType::Texture2DArray : TextureViewType::Texture2D;
    case TextureType::TextureCube:
        if (usage == TextureUsage::ShaderRead && TextureUtil::IsWholeCubeRange(sub))
        {
            return isArrayTexture ? TextureViewType::TextureCubeArray : TextureViewType::TextureCube;
        }
        // Shader languages have no RWTextureCube and no cube RenderTargets. Partial face ranges are viewed as a 2D
        // array.
        return TextureViewType::Texture2DArray;
    case TextureType::Texture3D:
        return TextureViewType::Texture3D;
    }
    std::unreachable();
}

} // namespace Texture_Internal

bool TextureUtil::IsWholeCubeRange(const TextureSubresource& subresource)
{
    return subresource.sliceCount > 0 && subresource.startSlice % GTextureCubeFaceCount == 0 &&
           subresource.sliceCount % GTextureCubeFaceCount == 0;
}

u32 TextureUtil::GetSubresourceIndex(const TextureDesc& desc, u16 mip, u32 slice, u32 plane)
{
    VEX_ASSERT(mip < desc.mips && slice < desc.GetSliceCount() && plane < desc.GetPlaneCount());
    return plane * (desc.mips * desc.GetSliceCount()) + static_cast<u32>(mip) + slice * desc.mips;
}

std::array<u32, 4> TextureUtil::GetClearColorBits(TextureFormat format, const std::array<float, 4>& color)
{
    const std::string_view type = FormatUtil::GetHLSLType(format);
    const bool isInteger = type.starts_with("uint") || type.starts_with("int");

    std::array<u32, 4> bits;
    std::ranges::transform(
        color,
        bits.begin(),
        [isInteger](float channel)
        { return isInteger ? static_cast<u32>(static_cast<i64>(channel)) : std::bit_cast<u32>(channel); });
    return bits;
}

std::tuple<u32, u32, u32> TextureUtil::GetMipSize(const TextureDesc& desc, u32 mip)
{
    VEX_ASSERT(mip < desc.mips);

    return { std::max(desc.width >> mip, 1u), std::max(desc.height >> mip, 1u), std::max(desc.GetDepth() >> mip, 1u) };
}

TextureViewType TextureUtil::ResolveViewType(const TextureDesc& desc,
                                             const TextureSubresource& resolvedSubresource,
                                             TextureUsage usage,
                                             std::optional<TextureViewType> viewTypeOverride)
{
    VEX_ASSERT(resolvedSubresource.mipCount != GTextureAllMips && resolvedSubresource.sliceCount != GTextureAllSlices,
               "ResolveViewType requires a resolved subresource.");
    if (viewTypeOverride)
    {
        VEX_ASSERT(usage == TextureUsage::ShaderRead || usage == TextureUsage::ShaderReadWrite,
                   "View type overrides are only meaningful for shader views.");
        return *viewTypeOverride;
    }
    return Texture_Internal::GetDefaultViewType(desc, resolvedSubresource, usage);
}

TextureFormat TextureUtil::GetCopyFormat(TextureFormat format, TextureAspect aspect)
{
    if (FormatUtil::IsDepthAndStencilFormat(format))
    {
        if (aspect == TextureAspect::Depth)
        {
            if (format == TextureFormat::D32_FLOAT_S8_UINT)
            {
                return TextureFormat::R32_FLOAT;
            }
            return TextureFormat::R32_UINT;
        }
        return TextureFormat::R8_UINT;
    }
    return format;
}

float TextureUtil::GetPixelByteSizeFromFormat(TextureFormat format)
{
    using enum TextureFormat;

    u8 index = std::to_underlying(format);

    if (index >= std::to_underlying(R8_UNORM) && index <= std::to_underlying(R8_SINT))
    {
        return 1;
    }

    if (index >= std::to_underlying(RG8_UNORM) && index <= std::to_underlying(RG8_SINT))
    {
        return 2;
    }

    if (index >= std::to_underlying(RGBA8_UNORM) && index <= std::to_underlying(BGRA8_UNORM))
    {
        return 4;
    }

    if (index >= std::to_underlying(R16_UINT) && index <= std::to_underlying(R16_FLOAT))
    {
        return 2;
    }

    if (index >= std::to_underlying(RG16_UINT) && index <= std::to_underlying(RG16_FLOAT))
    {
        return 4;
    }

    if (index >= std::to_underlying(RGBA16_UINT) && index <= std::to_underlying(RGBA16_FLOAT))
    {
        return 8;
    }

    if (index >= std::to_underlying(R32_UINT) && index <= std::to_underlying(R32_FLOAT))
    {
        return 4;
    }

    if (index >= std::to_underlying(RG32_UINT) && index <= std::to_underlying(RG32_FLOAT))
    {
        return 8;
    }

    if (index >= std::to_underlying(RGB32_UINT) && index <= std::to_underlying(RGB32_FLOAT))
    {
        return 12;
    }

    if (index >= std::to_underlying(RGBA32_UINT) && index <= std::to_underlying(RGBA32_FLOAT))
    {
        return 16;
    }

    if (index == std::to_underlying(D16_UNORM))
    {
        return 2;
    }

    if (index == std::to_underlying(D24_UNORM_S8_UINT) || index == std::to_underlying(D32_FLOAT))
    {
        return 4;
    }

    if (index == std::to_underlying(D32_FLOAT_S8_UINT))
    {
        return 5;
    }

    if (index >= std::to_underlying(RGB10A2_UNORM) && index <= std::to_underlying(RG11B10_FLOAT))
    {
        return 4;
    }

    if (index >= std::to_underlying(BC1_UNORM) && index <= std::to_underlying(BC1_UNORM))
    {
        return 0.5f;
    }

    if (index >= std::to_underlying(BC2_UNORM) && index <= std::to_underlying(BC3_UNORM))
    {
        return 1;
    }

    if (index >= std::to_underlying(BC4_UNORM) && index <= std::to_underlying(BC4_SNORM))
    {
        return 0.5f;
    }

    if (index >= std::to_underlying(BC5_UNORM) && index <= std::to_underlying(BC7_UNORM))
    {
        return 1;
    }

    VEX_ASSERT(false, "Cannot have 0 width pixel texture format....");
    return 0;
}

u32 TextureUtil::TextureAspectToPlaneIndex(TextureAspect aspect)
{
    if (aspect == TextureAspect::Stencil)
    {
        return 1;
    }
    return 0;
}

Flags<TextureAspect> TextureUtil::PlaneStartCountToTextureAspect(TextureFormat format, u32 startPlane, u32 planeCount)
{
    if (planeCount == 1 && FormatUtil::IsDepthAndStencilFormat(format))
    {
        if (startPlane == 0)
            return TextureAspect::Depth;
        if (startPlane == 1)
            return TextureAspect::Stencil;
    }

    return TextureAspect::All;
}

u64 TextureUtil::ComputeAlignedUploadBufferByteSize(const TextureDesc& desc, Span<const TextureRegion> uploadRegions)
{
    const float pixelByteSize = GetPixelByteSizeFromFormat(desc.format);
    // TODO(https://trello.com/c/zagAg2EK): accumulate in a u64 instead, a float is only exact here up to 8GB (sizes are
    // multiples of 512).
    float totalSize = 0;

    for (const TextureRegion& region : uploadRegions)
    {
        const u32 sliceCount = region.subresource.GetSliceCount(desc);

        VEX_CHECK(region.subresource.startSlice + sliceCount <= desc.GetSliceCount(),
                  "Cannot upload to a slice index ({}) greater or equal to the the texture's slice count ({})!",
                  region.subresource.startSlice + sliceCount,
                  desc.GetSliceCount());

        for (u16 mip = region.subresource.startMip;
             mip < region.subresource.startMip + region.subresource.GetMipCount(desc);
             ++mip)
        {
            const u32 width = region.extent.GetWidth(desc, mip);
            const u32 height = region.extent.GetHeight(desc, mip);
            const u32 depth = region.extent.GetDepth(desc, mip);

            // The staging buffer should have a row pitch alignment of 256 and mip alignment of 512 due to API
            // constraints.
            u64 regionSize = ByteUtil::AlignUp<u64>(width * pixelByteSize, RowPitchAlignment) * height * depth;
            totalSize += ByteUtil::AlignUp<u64>(regionSize, MipAlignment) * sliceCount;
        }
    }

    return std::ceil(totalSize);
}

u64 TextureUtil::ComputePackedTextureDataByteSize(const TextureDesc& desc, Span<const TextureRegion> uploadRegions)
{
    // Pixel byte size could be less than 1 (BlockCompressed formats).
    // TODO(https://trello.com/c/zagAg2EK): a float cannot represent every byte size above 16MB, this makes some large
    // uploads fail the size validation.
    float totalSize = 0;

    for (const TextureRegion& region : uploadRegions)
    {
        const float pixelByteSize =
            GetPixelByteSizeFromFormat(GetCopyFormat(desc.format, region.subresource.GetSingleAspect(desc)));

        const u32 sliceCount = region.subresource.GetSliceCount(desc);

        VEX_CHECK(region.subresource.startSlice + sliceCount <= desc.GetSliceCount(),
                  "Cannot upload to a slice index ({}) greater or equal to the the texture's slice count ({})!",
                  region.subresource.startSlice + sliceCount,
                  desc.GetSliceCount());

        for (u16 mip = region.subresource.startMip;
             mip < region.subresource.startMip + region.subresource.GetMipCount(desc);
             ++mip)
        {
            const u32 width = region.extent.GetWidth(desc, mip);
            const u32 height = region.extent.GetHeight(desc, mip);
            const u32 depth = region.extent.GetDepth(desc, mip);

            // Calculate tightly packed size for this region
            totalSize += width * pixelByteSize * height * depth * sliceCount;
        }
    }

    return static_cast<u64>(std::ceil(totalSize));
}

TextureDesc TextureDesc::CreateTexture2DDesc(std::string name,
                                             TextureFormat format,
                                             u32 width,
                                             u32 height,
                                             u16 mips,
                                             Flags<TextureUsage> usage,
                                             TextureClearValue clearValue,
                                             ResourceMemoryLocality memoryLocality)
{
    TextureDesc desc{
        .name = std::move(name),
        .type = TextureType::Texture2D,
        .format = format,
        .width = width,
        .height = height,
        .depthOrSliceCount = 1,
        .mips = mips,
        .usage = usage,
        .clearValue = std::move(clearValue),
        .memoryLocality = memoryLocality,
    };
    return desc;
}

TextureDesc TextureDesc::CreateTexture2DArrayDesc(std::string name,
                                                  TextureFormat format,
                                                  u32 width,
                                                  u32 height,
                                                  u32 arraySize,
                                                  u16 mips,
                                                  Flags<TextureUsage> usage,
                                                  TextureClearValue clearValue,
                                                  ResourceMemoryLocality memoryLocality)
{
    TextureDesc desc{
        .name = std::move(name),
        .type = TextureType::Texture2D,
        .format = format,
        .width = width,
        .height = height,
        .depthOrSliceCount = arraySize,
        .mips = mips,
        .usage = usage,
        .clearValue = std::move(clearValue),
        .memoryLocality = memoryLocality,
    };
    return desc;
}

TextureDesc TextureDesc::CreateTextureCubeDesc(std::string name,
                                               TextureFormat format,
                                               u32 faceSize,
                                               u16 mips,
                                               Flags<TextureUsage> usage,
                                               TextureClearValue clearValue,
                                               ResourceMemoryLocality memoryLocality)
{
    TextureDesc desc{
        .name = std::move(name),
        .type = TextureType::TextureCube,
        .format = format,
        .width = faceSize,
        .height = faceSize,
        .depthOrSliceCount = 1,
        .mips = mips,
        .usage = usage,
        .clearValue = std::move(clearValue),
        .memoryLocality = memoryLocality,
    };
    return desc;
}

TextureDesc TextureDesc::CreateTextureCubeArrayDesc(std::string name,
                                                    TextureFormat format,
                                                    u32 faceSize,
                                                    u32 arraySize,
                                                    u16 mips,
                                                    Flags<TextureUsage> usage,
                                                    TextureClearValue clearValue,
                                                    ResourceMemoryLocality memoryLocality)
{
    TextureDesc desc{
        .name = std::move(name),
        .type = TextureType::TextureCube,
        .format = format,
        .width = faceSize,
        .height = faceSize,
        .depthOrSliceCount = arraySize,
        .mips = mips,
        .usage = usage,
        .clearValue = std::move(clearValue),
        .memoryLocality = memoryLocality,
    };
    return desc;
}

TextureDesc TextureDesc::CreateTexture3DDesc(std::string name,
                                             TextureFormat format,
                                             u32 width,
                                             u32 height,
                                             u32 depth,
                                             u16 mips,
                                             Flags<TextureUsage> usage,
                                             TextureClearValue clearValue,
                                             ResourceMemoryLocality memoryLocality)
{
    TextureDesc desc{
        .name = std::move(name),
        .type = TextureType::Texture3D,
        .format = format,
        .width = width,
        .height = height,
        .depthOrSliceCount = depth,
        .mips = mips,
        .usage = usage,
        .clearValue = std::move(clearValue),
        .memoryLocality = memoryLocality,
    };
    return desc;
}

u16 TextureSubresource::GetMipCount(const TextureDesc& desc) const
{
    return mipCount == GTextureAllMips ? (desc.mips - startMip) : mipCount;
}

u32 TextureSubresource::GetSliceCount(const TextureDesc& desc) const
{
    return sliceCount == GTextureAllSlices ? (desc.GetSliceCount() - startSlice) : sliceCount;
}

u32 TextureSubresource::GetStartPlane() const
{
    if (aspect == TextureAspect::All)
    {
        return 0;
    }

    if (aspect.IsSet(TextureAspect::Color) || aspect.IsSet(TextureAspect::Depth))
    {
        return 0;
    }
    return aspect & TextureAspect::Stencil ? 1 : 0;
}

u32 TextureSubresource::GetPlaneCount(const TextureDesc& desc) const
{
    if (aspect == TextureAspect::All)
    {
        return FormatUtil::GetPlaneCount(desc.format);
    }

    u32 count = 0;
    if (aspect & TextureAspect::Stencil)
    {
        count++;
    }

    if (aspect & TextureAspect::Color || aspect & TextureAspect::Depth)
    {
        count++;
    }
    return count;
}

Flags<TextureAspect> TextureSubresource::GetAspect(const TextureDesc& desc) const
{
    const bool isDepthOrDepthStencil = FormatUtil::IsDepthOrDepthStencilFormat(desc.format);
    const bool isDepthOnly = FormatUtil::IsDepthOnlyFormat(desc.format);

    Flags cleanAspect = TextureAspect::None;
    if (aspect & TextureAspect::Color && !isDepthOrDepthStencil)
        cleanAspect |= TextureAspect::Color;
    if (aspect & TextureAspect::Depth && isDepthOrDepthStencil)
        cleanAspect |= TextureAspect::Depth;
    if (aspect & TextureAspect::Stencil && isDepthOrDepthStencil && !isDepthOnly)
        cleanAspect |= TextureAspect::Stencil;
    return cleanAspect;
}

TextureAspect TextureSubresource::GetSingleAspect(const TextureDesc& desc) const
{
    if (aspect == TextureAspect::All)
    {
        return static_cast<TextureAspect>(GetDefaultAspect(desc).data);
    }
    VEX_ASSERT((aspect & (aspect - 1)) == 0, "Tried to get single aspect when multiple were flagged");
    return static_cast<TextureAspect>(aspect.data);
}

Flags<TextureAspect> TextureSubresource::GetDefaultAspect(const TextureDesc& desc)
{
    if (FormatUtil::IsDepthOrDepthStencilFormat(desc.format))
    {
        return TextureAspect::Depth;
    }
    return TextureAspect::Color;
}

bool TextureSubresource::IsFullResource(const TextureDesc& desc) const
{
    return startMip == 0 && (mipCount == GTextureAllMips || mipCount == desc.mips) && startSlice == 0 &&
           (sliceCount == GTextureAllSlices || sliceCount == desc.GetSliceCount()) &&
           desc.GetPlaneCount() == GetPlaneCount(desc);
}

TextureSubresource TextureSubresource::Resolve(const TextureDesc& desc) const
{
    return TextureSubresource{
        .startMip = startMip,
        .mipCount = GetMipCount(desc),
        .startSlice = startSlice,
        .sliceCount = GetSliceCount(desc),
        .aspect = GetAspect(desc),
    };
}

std::tuple<u32, u32, u32> TextureRegion::GetExtents(const TextureDesc& desc, u16 mip) const
{
    return { extent.GetWidth(desc, mip), extent.GetHeight(desc, mip), extent.GetDepth(desc, mip) };
}

TextureRegion TextureRegion::AllMips(Flags<TextureAspect> aspect)
{
    // Defaults will specify all mips and all slices.
    return TextureRegion{ .subresource{ .aspect = aspect } };
}

TextureRegion TextureRegion::SingleMip(u16 mipIndex, Flags<TextureAspect> aspect)
{
    return TextureRegion{ .subresource = { .startMip = mipIndex, .mipCount = 1, .aspect = aspect } };
}

// TODO(https://trello.com/c/cxSMToId): an explicit extent is already in the mip's space (see
// ValidationUtil::ValidateTextureRegion), only GTextureExtentMax should be shifted by the mip. Copies with an explicit
// extent are too small for mips above 0.
u32 TextureExtent3D::GetWidth(const TextureDesc& desc, u16 mipIndex) const
{
    VEX_CHECK(mipIndex < desc.mips, "Cannot obtain the size of a mip that this texture does not possess.");
    return std::max(1u, (width == GTextureExtentMax ? desc.width : width) >> mipIndex);
}

u32 TextureExtent3D::GetHeight(const TextureDesc& desc, u16 mipIndex) const
{
    VEX_CHECK(mipIndex < desc.mips, "Cannot obtain the size of a mip that this texture does not possess.");
    return std::max(1u, (height == GTextureExtentMax ? desc.height : height) >> mipIndex);
}

u32 TextureExtent3D::GetDepth(const TextureDesc& desc, u16 mipIndex) const
{
    VEX_CHECK(mipIndex < desc.mips, "Cannot obtain the size of a mip that this texture does not possess.");
    return std::max(1u, (depth == GTextureExtentMax ? desc.GetDepth() : depth) >> mipIndex);
}

} // namespace vex
