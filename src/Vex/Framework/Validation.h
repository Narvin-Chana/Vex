#pragma once

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/ResourceCopy.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Utility/EnumFlags.h>

namespace vex
{

bool IsBindingUsageCompatibleWithBufferUsage(Flags<BufferUsage> usages, BufferBindingUsage bindingUsage);
void ValidateBufferDesc(const BufferDesc& desc);
void ValidateBufferCopyDesc(const BufferDesc& srcDesc, const BufferDesc& dstDesc, const BufferCopyDesc& copyDesc);
void ValidateBufferRegion(const BufferDesc& desc, const BufferRegion& region);
void ValidateSimpleBufferCopy(const BufferDesc& srcDesc, const BufferDesc& dstDesc);

bool IsBindingUsageCompatibleWithUsage(Flags<TextureUsage> usages, TextureBindingUsage bindingUsage);
void ValidateTextureDescription(const TextureDesc& desc);
void ValidateSubresource(const TextureDesc& desc, const TextureSubresource& subresource);
void ValidateRegion(const TextureDesc& desc, const TextureRegion& region);
void ValidateCopyDesc(const TextureDesc& srcDesc, const TextureDesc& dstDesc, const TextureCopyDesc& copyDesc);
void ValidateCompatibleTextureDescs(const TextureDesc& srcDesc, const TextureDesc& dstDesc);
void ValidateTextureClear(const TextureDesc& desc,
                          const TextureSubresource& subresource,
                          Span<const TextureClearRect> clearRects);
void ValidateViewTypeOverride(const TextureDesc& desc,
                              const TextureSubresource& subresource,
                              TextureUsage usage,
                              TextureViewType viewTypeOverride);

void ValidateBufferTextureCopyDesc(const BufferDesc& srcDesc,
                                   const TextureDesc& dstDesc,
                                   const BufferTextureCopyDesc& copyDesc);

} // namespace vex
