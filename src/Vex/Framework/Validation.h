#pragma once

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/ResourceCopy.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Utility/EnumFlags.h>

namespace vex
{

struct ValidationUtil
{
    static bool IsBindingUsageCompatibleWithBufferUsage(Flags<BufferUsage> usages, BufferBindingUsage bindingUsage);
    static void ValidateBufferDesc(const BufferDesc& desc);
    static void ValidateBufferCopyDesc(const BufferDesc& srcDesc,
                                       const BufferDesc& dstDesc,
                                       const BufferCopyDesc& copyDesc);
    static void ValidateBufferRegion(const BufferDesc& desc, const BufferRegion& region);
    static void ValidateSimpleBufferCopy(const BufferDesc& srcDesc, const BufferDesc& dstDesc);

    static bool IsBindingUsageCompatibleWithTextureUsage(Flags<TextureUsage> usages, TextureBindingUsage bindingUsage);
    static void ValidateTextureDesc(const TextureDesc& desc);
    static void ValidateTextureSubresource(const TextureDesc& desc, const TextureSubresource& subresource);
    static void ValidateTextureRegion(const TextureDesc& desc, const TextureRegion& region);
    static void ValidateTextureCopyDesc(const TextureDesc& srcDesc,
                                        const TextureDesc& dstDesc,
                                        const TextureCopyDesc& copyDesc);
    static void ValidateSimpleTextureCopy(const TextureDesc& srcDesc, const TextureDesc& dstDesc);
    static void ValidateTextureClear(const TextureDesc& desc,
                                     const TextureSubresource& subresource,
                                     Span<const TextureClearRect> clearRects);
    static void ValidateTextureViewTypeOverride(const TextureDesc& desc,
                                                const TextureSubresource& subresource,
                                                TextureUsage usage,
                                                TextureViewType viewTypeOverride);

    static void ValidateBufferTextureCopyDesc(const BufferDesc& srcDesc,
                                              const TextureDesc& dstDesc,
                                              const BufferTextureCopyDesc& copyDesc);
};

} // namespace vex
