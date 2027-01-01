#pragma once

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/DrawHelpers.h>
#include <Vex/Core/QueueType.h>
#include <Vex/Core/RayTracing.h>
#include <Vex/Core/ResourceCopy.h>
#include <Vex/Core/ShaderView.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/TextureSampler.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIFwd.h>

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
    static void ValidateBufferClear(const BufferDesc& desc, const BufferRegion& region, QueueType queueType);
    static void ValidateBufferShaderView(const BufferDesc& desc,
                                         const BufferViewDesc& viewDesc,
                                         const RHIPhysicalDevice& physicalDevice);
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
                                     QueueType queueType);
    static void ValidateTextureViewTypeOverride(const TextureDesc& desc,
                                                const TextureSubresource& subresource,
                                                TextureUsage usage,
                                                TextureViewType viewTypeOverride);
    static void ValidateTextureShaderView(const TextureDesc& desc, TextureUsage usage, bool isSRGB = false);
    static void ValidateTextureShaderView(const TextureDesc& desc, const TextureViewDesc& viewDesc);

    static void ValidateBufferTextureCopyDesc(const BufferDesc& srcDesc,
                                              const TextureDesc& dstDesc,
                                              const BufferTextureCopyDesc& copyDesc);

    static void ValidateStaticSamplers(Span<const StaticTextureSampler> staticSamplers);
    static void ValidateDrawDesc(const DrawDesc& desc, const RHIPhysicalDevice& physicalDevice);
    static void ValidateDispatchMeshDesc(const DispatchMeshDesc& desc, const RHIPhysicalDevice& physicalDevice);
    static void ValidateStencilReference(u8 frontStencilReference,
                                         u8 backStencilReference,
                                         const RHIPhysicalDevice& physicalDevice);
    static void ValidateComputeShader(const ShaderView& computeShader);
    static void ValidateRayTracingShaderCollection(const RayTracingShaderCollection& shaderCollection);
};

} // namespace vex
