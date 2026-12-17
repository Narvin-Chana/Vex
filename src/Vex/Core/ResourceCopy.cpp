#include "ResourceCopy.h"

#include <cstring>

#include <Vex/Core/Utility/ByteUtils.h>

namespace vex
{

namespace TextureCopyUtil
{
void ValidateBufferTextureCopyDesc(const BufferDesc& srcDesc,
                                   const TextureDesc& dstDesc,
                                   const BufferTextureCopyDesc& copyDesc)
{
    BufferUtil::ValidateBufferRegion(srcDesc, copyDesc.bufferRegion);
    TextureUtil::ValidateRegion(dstDesc, copyDesc.textureRegion);
}

// TODO(https://trello.com/c/FS9NITw6): Add support for texture region offsets
void ReadTextureDataAligned(const TextureDesc& desc,
                            Span<const TextureRegion> textureRegions,
                            Span<const byte> alignedTextureData,
                            Span<byte> packedOutputData)

{
    const byte* srcData = alignedTextureData.data();
    byte* dstData = packedOutputData.data();
    u64 srcOffset = 0;
    u64 dstOffset = 0;

    for (const auto& region : textureRegions)
    {
        const u32 bytesPerPixel = static_cast<u32>(TextureUtil::GetPixelByteSizeFromFormat(
            TextureUtil::GetCopyFormat(desc.format, region.subresource.GetSingleAspect(desc))));

        for (u16 mip = 0; mip < region.subresource.GetMipCount(desc); ++mip)
        {
            const u32 mipWidth = region.extent.GetWidth(desc, region.subresource.startMip + mip);
            const u32 mipHeight = region.extent.GetHeight(desc, region.subresource.startMip + mip);
            const u32 mipDepth = region.extent.GetDepth(desc, region.subresource.startMip + mip);

            const u32 packedRowPitch = mipWidth * bytesPerPixel;
            const u32 alignedRowPitch = ByteUtil::AlignUp<u32>(packedRowPitch, TextureUtil::RowPitchAlignment);
            const u32 packedSlicePitch = packedRowPitch * mipHeight;
            const u32 alignedSlicePitch =
                ByteUtil::AlignUp<u32>(alignedRowPitch * mipHeight, TextureUtil::SliceAlignment);

            const u32 sliceCount = region.subresource.GetSliceCount(desc);

            for (u32 slice = 0; slice < sliceCount; slice++)
            {
                // Copy each depth slice (for 3D textures).
                for (u32 depthSlice = 0; depthSlice < mipDepth; ++depthSlice)
                {
                    // Copy each row one-by-one with alignment.
                    for (u32 row = 0; row < mipHeight; ++row)
                    {
                        // From aligned to packed
                        const byte* srcRow =
                            srcData + srcOffset + (depthSlice + slice) * alignedSlicePitch + row * alignedRowPitch;
                        byte* dstRow =
                            dstData + dstOffset + (depthSlice + slice) * packedSlicePitch + row * packedRowPitch;

                        std::memcpy(dstRow, srcRow, packedRowPitch);
                    }
                }
            }

            // Move to next region in the packed source data.
            u64 alignedMipByteSize = static_cast<u64>(alignedSlicePitch) * (mipDepth * sliceCount);
            srcOffset += ByteUtil::AlignUp<u64>(alignedMipByteSize, TextureUtil::MipAlignment);

            // Move to next aligned position in staging buffer.
            dstOffset += static_cast<u64>(packedSlicePitch) * (mipDepth * sliceCount);
        }
    }
}

// TODO(https://trello.com/c/FS9NITw6): Add support for texture region offsets, and handle the fact that we return a
// float pixel byte size!
void WriteTextureDataAligned(const TextureDesc& desc,
                             Span<const TextureRegion> textureRegions,
                             Span<const byte> packedData,
                             Span<byte> alignedOutData)
{
    const u32 bytesPerPixel = TextureUtil::GetPixelByteSizeFromFormat(desc.format);
    const byte* srcData = packedData.data();
    byte* dstData = alignedOutData.data();
    u64 srcOffset = 0;
    u64 dstOffset = 0;

    for (const TextureRegion& region : textureRegions)
    {
        for (u16 mip = 0; mip < region.subresource.GetMipCount(desc); ++mip)
        {
            const u32 mipWidth = region.extent.GetWidth(desc, region.subresource.startMip + mip);
            const u32 mipHeight = region.extent.GetHeight(desc, region.subresource.startMip + mip);
            const u32 mipDepth = region.extent.GetDepth(desc, region.subresource.startMip + mip);

            const u32 packedRowPitch = mipWidth * bytesPerPixel;
            const u32 alignedRowPitch = ByteUtil::AlignUp<u32>(packedRowPitch, TextureUtil::RowPitchAlignment);
            const u32 packedSlicePitch = packedRowPitch * mipHeight;
            const u32 alignedSlicePitch =
                ByteUtil::AlignUp<u32>(alignedRowPitch * mipHeight, TextureUtil::SliceAlignment);

            const u32 sliceCount = region.subresource.GetSliceCount(desc);

            for (u32 slice = 0; slice < sliceCount; slice++)
            {
                // Copy each depth slice (for 3D textures).
                for (u32 depthSlice = 0; depthSlice < mipDepth; ++depthSlice)
                {
                    // Copy each row one-by-one with alignment.
                    for (u32 row = 0; row < mipHeight; ++row)
                    {
                        const byte* srcRow =
                            srcData + srcOffset + (depthSlice + slice) * packedSlicePitch + row * packedRowPitch;
                        byte* dstRow =
                            dstData + dstOffset + (depthSlice + slice) * alignedSlicePitch + row * alignedRowPitch;

                        std::memcpy(dstRow, srcRow, packedRowPitch);
#if !VEX_SHIPPING
                        // Zero out padding bytes for debugging purposes.
                        if (alignedRowPitch > packedRowPitch)
                        {
                            std::memset(dstRow + packedRowPitch, 0, alignedRowPitch - packedRowPitch);
                        }
#endif
                    }
                }
            }
            // Move to next region in the packed source data.
            srcOffset += static_cast<u64>(packedSlicePitch) * (mipDepth * sliceCount);

            // Move to next aligned position in staging buffer.
            u64 alignedMipByteSize = static_cast<u64>(alignedSlicePitch) * (mipDepth * sliceCount);
            dstOffset += ByteUtil::AlignUp<u64>(alignedMipByteSize, TextureUtil::MipAlignment);
        }
    }
}

} // namespace TextureCopyUtil

std::vector<BufferTextureCopyDesc> BufferTextureCopyDesc::AllMips(const TextureDesc& desc)
{
    const float texelByteSize = TextureUtil::GetPixelByteSizeFromFormat(desc.format);

    TextureExtent3D mipSize{ desc.width, desc.height, desc.GetDepth() };

    std::vector<BufferTextureCopyDesc> bufferTextureCopyDescriptions;
    bufferTextureCopyDescriptions.reserve(desc.mips);

    u64 bufferOffset = 0;
    for (u16 mip = 0; mip < desc.mips; ++mip)
    {
        // Calculate aligned dimensions for this mip level
        const u32 packedRowSize = mipSize.width * texelByteSize;
        const u32 alignedRowPitch = ByteUtil::AlignUp<u32>(packedRowSize, TextureUtil::RowPitchAlignment);
        const u32 alignedSlicePitch = alignedRowPitch * mipSize.height;

        u32 depthCount, sliceCount;
        if (desc.type == TextureType::Texture3D)
        {
            // For 3D textures: depth changes per mip, array count is always 1.
            depthCount = mipSize.depth;
            sliceCount = 1;
        }
        else
        {
            // For 2D array textures: depth is always 1, array count is constant.
            depthCount = 1;
            sliceCount = desc.depthOrSliceCount;
        }

        const u32 totalSlices = depthCount * sliceCount;
        const u64 alignedMipByteSize = static_cast<u64>(alignedSlicePitch) * totalSlices;

        bufferTextureCopyDescriptions.push_back(BufferTextureCopyDesc{
            .bufferRegion = BufferRegion{ .byteOffset = bufferOffset, .byteSize = alignedMipByteSize },
            .textureRegion =
                TextureRegion{
                    .subresource = { .startMip = mip,
                                     .mipCount = 1,
                                     .startSlice = 0,
                                     .sliceCount = sliceCount,
                                     .aspect = TextureSubresource::GetDefaultAspect(desc), },
                    .extent = { mipSize.width, mipSize.height, mipSize.depth },
                },
        });

        bufferOffset += alignedMipByteSize;
        bufferOffset = ByteUtil::AlignUp<u64>(bufferOffset, TextureUtil::MipAlignment);
        mipSize = TextureExtent3D{
            std::max(1u, mipSize.width / 2u),
            std::max(1u, mipSize.height / 2u),
            std::max(1u, mipSize.depth / 2u),
        };
    }
    return bufferTextureCopyDescriptions;
}

std::vector<BufferTextureCopyDesc> BufferTextureCopyDesc::SingleMip(u16 mipIndex, const TextureDesc& desc)
{
    const float texelByteSize = TextureUtil::GetPixelByteSizeFromFormat(desc.format);

    std::vector<BufferTextureCopyDesc> bufferTextureCopyDescriptions(desc.GetSliceCount());

    TextureExtent3D mipSize{
        std::max(1u, desc.width >> mipIndex),
        std::max(1u, desc.height >> mipIndex),
        std::max(1u, desc.GetDepth() >> mipIndex),
    };

    // Calculate aligned dimensions for this mip level
    const u32 packedRowSize = mipSize.width * texelByteSize;
    const u32 alignedRowPitch = ByteUtil::AlignUp<u32>(packedRowSize, TextureUtil::RowPitchAlignment);
    const u32 alignedSlicePitch = alignedRowPitch * mipSize.height;

    u32 depthCount, sliceCount;
    if (desc.type == TextureType::Texture3D)
    {
        // For 3D textures: depth changes per mip, array count is always 1.
        depthCount = mipSize.depth;
        sliceCount = 1;
    }
    else
    {
        // For 2D array textures: depth is always 1, array count is constant.
        depthCount = 1;
        sliceCount = desc.depthOrSliceCount;
    }

    const u32 totalSlices = depthCount * sliceCount;
    const u64 alignedMipByteSize = static_cast<u64>(alignedSlicePitch) * totalSlices;

    bufferTextureCopyDescriptions.push_back(BufferTextureCopyDesc{
        .bufferRegion = BufferRegion{ .byteOffset = 0, .byteSize = alignedMipByteSize },
        .textureRegion =
            TextureRegion{
                .subresource = { .startMip = mipIndex,
                                 .mipCount = 1,
                                 .startSlice = 0,
                                 .sliceCount = sliceCount,
                                 .aspect = TextureSubresource::GetDefaultAspect(desc), },
                .extent = { mipSize.width, mipSize.height, mipSize.depth },
            },
    });

    return bufferTextureCopyDescriptions;
}

} // namespace vex