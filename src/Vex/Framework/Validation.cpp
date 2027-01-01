#include "Validation.h"

#include <Vex/Core/Formats.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/Formattable.h>
#include <VexMacros.h>

#include <Vex/RHI/RHIPhysicalDevice.h>

namespace vex
{

static constexpr u64 UniformBufferOffsetMultiple = 256;

bool ValidationUtil::IsBindingUsageCompatibleWithBufferUsage(Flags<BufferUsage> usages, BufferBindingUsage bindingUsage)
{
    if (bindingUsage == BufferBindingUsage::UniformBuffer)
    {
        return usages & BufferUsage::ShaderReadUniform;
    }

    if (bindingUsage == BufferBindingUsage::StructuredBuffer || bindingUsage == BufferBindingUsage::ByteAddressBuffer)
    {
        return usages & BufferUsage::ShaderRead;
    }

    if (bindingUsage == BufferBindingUsage::RWStructuredBuffer ||
        bindingUsage == BufferBindingUsage::RWByteAddressBuffer)
    {
        return usages & BufferUsage::ShaderReadWrite;
    }

    return true;
}

void ValidationUtil::ValidateBufferDesc(const BufferDesc& desc)
{
    VEX_CHECK(!desc.name.empty(), "The buffer needs a name on creation.");
    VEX_CHECK(desc.byteSize != 0, "Buffer \"{}\" must have a size greater than 0", desc.name);
}

void ValidationUtil::ValidateBufferCopyDesc(const BufferDesc& srcDesc,
                                            const BufferDesc& dstDesc,
                                            const BufferCopyDesc& copyDesc)
{
    const u64 byteSize = copyDesc.GetByteSize(srcDesc);
    ValidateBufferRegion(srcDesc, { copyDesc.srcOffset, byteSize });
    ValidateBufferRegion(dstDesc, { copyDesc.dstOffset, byteSize });
}

void ValidationUtil::ValidateBufferRegion(const BufferDesc& desc, const BufferRegion& region)
{
    VEX_CHECK(region.byteOffset < desc.byteSize,
              "Invalid region for resource \"{}\": The buffer's offset ({}) cannot be larger than the "
              "actual buffer's byte size ({}).",
              desc.name,
              region.byteOffset,
              desc.byteSize);

    if (region.byteSize != GBufferWholeSize)
    {
        VEX_CHECK(region.byteOffset + region.GetByteSize(desc) <= desc.byteSize,
                  "Invalid region for resource \"{}\": The region accesses more bytes than available, "
                  "region offset: {}, region byteSize: {}, "
                  " buffer byteSize {}",
                  desc.name,
                  region.byteOffset,
                  region.GetByteSize(desc),
                  desc.byteSize);
    }
}

void ValidationUtil::ValidateBufferShaderView(const BufferDesc& desc,
                                              const BufferViewDesc& viewDesc,
                                              const RHIPhysicalDevice& physicalDevice)
{
    if (viewDesc.isAccelerationStructure)
    {
        VEX_CHECK(desc.usage.IsSet(BufferUsage::AccelerationStructure),
                  "Invalid shader view for buffer \"{}\": The buffer does not store an acceleration structure.",
                  desc.name);
        return;
    }

    const BufferBindingUsage usage = viewDesc.usage;
    const BufferRegion& region = viewDesc.region;

    VEX_CHECK(usage != BufferBindingUsage::Invalid,
              "Invalid shader view for buffer \"{}\": The view's usage must be set.",
              desc.name);
    VEX_CHECK(IsBindingUsageCompatibleWithBufferUsage(desc.usage, usage),
              "Invalid shader view for buffer \"{}\": The buffer was not created with a usage that allows {} views.",
              desc.name,
              usage);

    ValidateBufferRegion(desc, region);
    const u64 byteSize = region.GetByteSize(desc);

    if (usage == BufferBindingUsage::UniformBuffer)
    {
        VEX_CHECK(region.byteOffset % UniformBufferOffsetMultiple == 0,
                  "Invalid shader view for buffer \"{}\": The offset of a uniform buffer ({}) must be a multiple of {} "
                  "bytes.",
                  desc.name,
                  region.byteOffset,
                  UniformBufferOffsetMultiple);
    }
    else if (usage == BufferBindingUsage::StructuredBuffer || usage == BufferBindingUsage::RWStructuredBuffer)
    {
        VEX_CHECK(viewDesc.strideByteSize > 0,
                  "Invalid shader view for buffer \"{}\": The stride of a structured buffer must be non-zero.",
                  desc.name);
        VEX_CHECK(region.byteOffset % viewDesc.strideByteSize == 0 && byteSize % viewDesc.strideByteSize == 0,
                  "Invalid shader view for buffer \"{}\": The offset ({}) and size ({}) of a structured buffer must be "
                  "multiples of its stride ({}).",
                  desc.name,
                  region.byteOffset,
                  byteSize,
                  viewDesc.strideByteSize);
    }
    else
    {
        VEX_CHECK(
            region.byteOffset % GByteAddressBufferOffsetMultiple == 0 &&
                (byteSize % GByteAddressBufferOffsetMultiple == 0 || region.byteOffset + byteSize == desc.byteSize),
            "Invalid shader view for buffer \"{}\": The offset ({}) and size ({}) of a byte address buffer must be "
            "multiples of {} bytes.",
            desc.name,
            region.byteOffset,
            byteSize,
            GByteAddressBufferOffsetMultiple);
    }

    if (usage != BufferBindingUsage::UniformBuffer)
    {
        const u64 offsetAlignment = physicalDevice.GetMinStorageBufferOffsetAlignment();
        VEX_CHECK(
            region.byteOffset % offsetAlignment == 0,
            "Invalid shader view for buffer \"{}\": The offset ({}) must be a multiple of {} bytes on this device.",
            desc.name,
            region.byteOffset,
            offsetAlignment);
    }
}

void ValidationUtil::ValidateSimpleBufferCopy(const BufferDesc& srcDesc, const BufferDesc& dstDesc)
{
    VEX_CHECK(srcDesc.byteSize <= dstDesc.byteSize,
              "Source buffer must fit in destination buffer for simple copy: Source size: {}, Dest size: {}",
              srcDesc.byteSize,
              dstDesc.byteSize);
}

void ValidationUtil::ValidateTextureDesc(const TextureDesc& desc)
{
    VEX_CHECK(desc.width != 0,
              "Invalid Texture description for texture \"{}\": Cannot create a texture with a width of 0.",
              desc.name);
    VEX_CHECK(desc.height != 0,
              "Invalid Texture description for texture \"{}\": Cannot create a texture with a height of 0.",
              desc.name);
    VEX_CHECK(desc.GetDepth() != 0,
              "Invalid Texture description for texture \"{}\": Cannot create a texture with a depth of 0.",
              desc.name);
    VEX_CHECK(desc.GetSliceCount() != 0,
              "Invalid Texture description for texture \"{}\": Cannot create a texture with a slice count of 0.",
              desc.name);

    VEX_CHECK(desc.type != TextureType::Texture3D || !(desc.usage & TextureUsage::DepthStencil),
              "Invalid Texture description for texture \"{}\": A 3D texture cannot have the DepthStencil usage.",
              desc.name);

    bool isDepthStencilFormat = FormatUtil::IsDepthOrDepthStencilFormat(desc.format);
    if (isDepthStencilFormat && !(desc.usage & TextureUsage::DepthStencil))
    {
        VEX_LOG(Fatal,
                "Invalid Texture description for texture \"{}\": A texture that has a DepthStencil usage must have a "
                "format that supports it",
                desc.name);
    }

    if (!isDepthStencilFormat && (desc.usage & TextureUsage::DepthStencil))
    {
        VEX_LOG(Fatal,
                "Invalid Texture description for texture \"{}\": A texture that has a non-depth-stencil compatible "
                "format must allow for DepthStencil usage.",
                desc.name);
    }

    if ((desc.usage & TextureUsage::RenderTarget) && (desc.usage & TextureUsage::DepthStencil))
    {
        VEX_LOG(Fatal,
                "Invalid Texture description for texture \"{}\": A texture cannot have both RenderTarget AND "
                "DepthStencil usage.",
                desc.name);
    }
}

bool ValidationUtil::IsBindingUsageCompatibleWithTextureUsage(Flags<TextureUsage> usages,
                                                              TextureBindingUsage bindingUsage)
{
    if (bindingUsage == TextureBindingUsage::ShaderRead)
    {
        return usages & TextureUsage::ShaderRead;
    }

    if (bindingUsage == TextureBindingUsage::ShaderReadWrite)
    {
        return usages & TextureUsage::ShaderReadWrite;
    }

    return true;
}

void ValidationUtil::ValidateTextureSubresource(const TextureDesc& desc, const TextureSubresource& subresource)
{
    VEX_CHECK(subresource.startMip < desc.mips,
              "Invalid subresource for resource \"{}\": The subresource's startMip ({}) cannot be larger than the "
              "actual texture's mip count ({}).",
              desc.name,
              subresource.startMip,
              desc.mips);

    if (subresource.mipCount != GTextureAllMips)
    {
        VEX_CHECK(
            subresource.startMip + subresource.GetMipCount(desc) <= desc.mips,
            "Invalid subresource for resource \"{}\": TextureSubresource accesses more mips than available, startMip : "
            "{}, mipCount: "
            "{}, texture mip count: {}",
            desc.name,
            subresource.startMip,
            subresource.GetMipCount(desc),
            desc.mips);
    }

    VEX_CHECK(
        subresource.startSlice < desc.GetSliceCount(),
        "Invalid subresource for resource \"{}\": The subresource's starting slice ({}) cannot be larger than the "
        "actual texture's array size ({}).",
        desc.name,
        subresource.startSlice,
        desc.GetSliceCount());

    if (subresource.sliceCount != GTextureAllSlices)
    {
        VEX_CHECK(subresource.startSlice + subresource.sliceCount <= desc.GetSliceCount(),
                  "Invalid subresource for resource \"{}\": The subresource accesses more slices than available, "
                  "startSlice: {}, sliceCount: {}, "
                  " texture slice count {}",
                  desc.name,
                  subresource.startSlice,
                  subresource.sliceCount,
                  desc.GetSliceCount());
    }

    if (subresource.aspect != TextureAspect::All)
    {
        if (FormatUtil::IsDepthOrDepthStencilFormat(desc.format))
        {
            VEX_CHECK((subresource.aspect & TextureAspect::Color) == 0,
                      "Invalid subresource for resource \"{}\": Cannot use color aspect for depth stencil resource.",
                      desc.name);
        }
        else
        {
            VEX_CHECK((subresource.aspect & TextureAspect::Color) == TextureAspect::Color,
                      "Invalid subresource for resource \"{}\": Cannot use depth/stencil aspects for a color resource.",
                      desc.name);
        }

        if (FormatUtil::IsDepthOnlyFormat(desc.format))
        {
            VEX_CHECK((subresource.aspect & TextureAspect::Stencil) == 0,
                      "Invalid subresource for resource \"{}\": Cannot use stencil aspect for depth-only resource.",
                      desc.name);
        }
    }
}

void ValidationUtil::ValidateTextureRegion(const TextureDesc& desc, const TextureRegion& region)
{
    ValidateTextureSubresource(desc, region.subresource);

    // If any of the extents is not set to GTextureExtentMax, we validate that the underlying subresource only has 1
    // mip! (this requires a span of regions, since the extent is only valid for one mip).
    if (region.extent.width != GTextureExtentMax || region.extent.height != GTextureExtentMax ||
        region.extent.depth != GTextureExtentMax)
    {
        VEX_CHECK(region.subresource.GetMipCount(desc) == 1,
                  "Invalid region for resource \"{}\": If you use a non-default region extent, your region may only "
                  "describe a single mip.",
                  desc.name);
    }

    auto [mipWidth, mipHeight, mipDepth] = TextureUtil::GetMipSize(desc, region.subresource.startMip);
    for (u32 mip = region.subresource.startMip;
         mip < region.subresource.startMip + region.subresource.GetMipCount(desc);
         ++mip)
    {
        VEX_CHECK(region.offset.x < mipWidth && region.offset.y < mipHeight && region.offset.z < mipDepth,
                  "Invalid region for resource \"{}\": Region offset is beyond the mip's resource size. Mip size: "
                  "{}x{}x{}, region offset: {}x{}x{}",
                  desc.name,
                  mipWidth,
                  mipHeight,
                  mipDepth,
                  region.offset.x,
                  region.offset.y,
                  region.offset.z);

        const u32 offsetExtentWidth =
            (region.extent.width != GTextureExtentMax) ? region.offset.x + region.extent.width : mipWidth;
        const u32 offsetExtentHeight =
            (region.extent.height != GTextureExtentMax) ? region.offset.y + region.extent.height : mipHeight;
        const u32 offsetExtentDepth =
            (region.extent.depth != GTextureExtentMax) ? region.offset.z + region.extent.depth : mipDepth;
        VEX_CHECK(offsetExtentWidth <= mipWidth && offsetExtentHeight <= mipHeight && offsetExtentDepth <= mipDepth,
                  "Invalid region for resource \"{}\": Region extent goes beyond mip {} size: Extent + offset: "
                  "{}x{}x{}, Mip size: {}x{}x{}",
                  desc.name,
                  mip,
                  offsetExtentWidth,
                  offsetExtentHeight,
                  offsetExtentDepth,
                  mipWidth,
                  mipHeight,
                  mipDepth);

        mipWidth = std::max(1u, mipWidth / 2u);
        mipHeight = std::max(1u, mipHeight / 2u);
        mipDepth = std::max(1u, mipDepth / 2u);
    }
}

void ValidationUtil::ValidateTextureCopyDesc(const TextureDesc& srcDesc,
                                             const TextureDesc& dstDesc,
                                             const TextureCopyDesc& copyDesc)
{
    ValidateTextureRegion(srcDesc, copyDesc.srcRegion);
    ValidateTextureRegion(dstDesc, copyDesc.dstRegion);
    VEX_CHECK(copyDesc.srcRegion.extent == copyDesc.dstRegion.extent,
              "A texture copy's src and dst extents should match!");
}

void ValidationUtil::ValidateSimpleTextureCopy(const TextureDesc& srcDesc, const TextureDesc& dstDesc)
{
    VEX_CHECK(srcDesc.depthOrSliceCount == dstDesc.depthOrSliceCount && srcDesc.width == dstDesc.width &&
                  srcDesc.height == dstDesc.height && srcDesc.mips == dstDesc.mips &&
                  srcDesc.format == dstDesc.format && srcDesc.type == dstDesc.type,
              "Textures must have the same width, height, depth/array size, mips, format and type to be able to do a "
              "simple copy");
}

void ValidationUtil::ValidateTextureClear(const TextureDesc& desc,
                                          const TextureSubresource& subresource,
                                          Span<const TextureClearRect> clearRects)
{
    VEX_CHECK(
        desc.usage & (TextureUsage::RenderTarget | TextureUsage::DepthStencil),
        "ClearUsage not supported on texture {}, it must be either usable as a render target or as a depth stencil!",
        desc.name);

    ValidateTextureSubresource(desc, subresource);

    if (!clearRects.empty())
    {
        VEX_CHECK(subresource.GetMipCount(desc) == 1,
                  "Erroring clearing texture {}: ClearTexture with clearRects requires a single mip: rect coordinates "
                  "are in that mip's pixel space. "
                  "If you need to clear rects on multiple mips, call ClearTexture multiple times.",
                  desc.name);

        // Ensure that the requested offset+extent don't surpass the texture's size.
        const u16 clearMip = subresource.startMip;
        const auto [mipW, mipH, mipD] = TextureUtil::GetMipSize(desc, clearMip);
        for (const auto& rect : clearRects)
        {
            VEX_CHECK(rect.offsetX >= 0 && static_cast<u32>(rect.offsetX) < mipW,
                      "Error clearing texture {}: OffsetX ({}) must be in [0, {}) at mip {}.",
                      desc.name,
                      rect.offsetX,
                      mipW,
                      clearMip);
            VEX_CHECK(rect.offsetY >= 0 && static_cast<u32>(rect.offsetY) < mipH,
                      "Error clearing texture {}: OffsetY ({}) must be in [0, {}) at mip {}.",
                      desc.name,
                      rect.offsetY,
                      mipH,
                      clearMip);

            const u32 extentX = rect.GetExtentX(desc, clearMip);
            VEX_CHECK(static_cast<u64>(rect.offsetX) + extentX <= mipW,
                      "Error clearing texture {}: ExtentX ({}) + OffsetX ({}), aka {}, would surpass the texture's "
                      "width ({}) at mip {}.",
                      desc.name,
                      extentX,
                      rect.offsetX,
                      extentX + rect.offsetX,
                      mipW,
                      clearMip);

            const u32 extentY = rect.GetExtentY(desc, clearMip);
            VEX_CHECK(static_cast<u64>(rect.offsetY) + extentY <= mipH,
                      "Error clearing texture {}: ExtentY ({}) + OffsetY ({}), aka {}, would surpass the texture's "
                      "height ({}) at mip {}.",
                      desc.name,
                      extentY,
                      rect.offsetY,
                      extentY + rect.offsetY,
                      mipH,
                      clearMip);
        }
    }
}

void ValidationUtil::ValidateTextureViewTypeOverride(const TextureDesc& desc,
                                                     const TextureSubresource& subresource,
                                                     TextureUsage usage,
                                                     TextureViewType viewTypeOverride)
{
    const bool isShaderRead = usage == TextureUsage::ShaderRead;
    switch (viewTypeOverride)
    {
    case TextureViewType::Texture2D:
        // DX12 Texture2D views cannot address an array slice.
        VEX_CHECK(desc.type != TextureType::Texture3D && subresource.startSlice == 0 && subresource.sliceCount == 1,
                  "Texture \"{}\": a Texture2D view must cover exactly slice 0.",
                  desc.name);
        break;
    case TextureViewType::Texture2DArray:
        VEX_CHECK(desc.type != TextureType::Texture3D,
                  "Texture \"{}\": a 3D texture cannot be viewed as a Texture2DArray.",
                  desc.name);
        break;
    case TextureViewType::TextureCube:
        // DX12 TextureCube views cannot address a cube other than the first.
        VEX_CHECK(desc.type == TextureType::TextureCube && isShaderRead && subresource.startSlice == 0 &&
                      subresource.sliceCount == GTextureCubeFaceCount,
                  "Texture \"{}\": a TextureCube view must be a ShaderRead of the first cube's 6 faces.",
                  desc.name);
        break;
    case TextureViewType::TextureCubeArray:
        VEX_CHECK(desc.type == TextureType::TextureCube && isShaderRead && TextureUtil::IsWholeCubeRange(subresource),
                  "Texture \"{}\": a TextureCubeArray view must be a ShaderRead of whole, cube-aligned faces.",
                  desc.name);
        break;
    case TextureViewType::Texture3D:
        VEX_CHECK(desc.type == TextureType::Texture3D,
                  "Texture \"{}\": only 3D textures can be viewed as Texture3D.",
                  desc.name);
        break;
    }
}

void ValidationUtil::ValidateTextureShaderView(const TextureDesc& desc, TextureUsage usage, bool isSRGB)
{
    VEX_CHECK(desc.usage.IsSet(usage),
              "Invalid shader view for texture \"{}\": The texture was not created with the {} usage.",
              desc.name,
              usage);
    VEX_CHECK(!isSRGB || usage == TextureUsage::ShaderRead,
              "Invalid shader view for texture \"{}\": A ShaderReadWrite view cannot be SRGB.",
              desc.name);
    VEX_CHECK(!isSRGB || FormatUtil::HasSRGBEquivalent(desc.format),
              "Invalid shader view for texture \"{}\": The texture's format ({}) has no SRGB equivalent.",
              desc.name,
              desc.format);
}

void ValidationUtil::ValidateTextureShaderView(const TextureDesc& desc, const TextureViewDesc& viewDesc)
{
    ValidateTextureShaderView(desc, viewDesc.usage, viewDesc.isSRGB);
    ValidateTextureSubresource(desc, viewDesc.subresource);
    VEX_CHECK(viewDesc.format == desc.format && viewDesc.subresource == viewDesc.subresource.Resolve(desc),
              "Invalid shader view for texture \"{}\": The view description must be obtained from "
              "TextureViewDesc::Create.",
              desc.name);
    ValidateTextureViewTypeOverride(desc, viewDesc.subresource, viewDesc.usage, viewDesc.viewType);
}

void ValidationUtil::ValidateBufferTextureCopyDesc(const BufferDesc& srcDesc,
                                                   const TextureDesc& dstDesc,
                                                   const BufferTextureCopyDesc& copyDesc)
{
    ValidateBufferRegion(srcDesc, copyDesc.bufferRegion);
    ValidateTextureRegion(dstDesc, copyDesc.textureRegion);
}

namespace Validation_Internal
{
static void ValidateShader(const ShaderView& shader, ShaderType expectedType, std::string_view usage)
{
    VEX_CHECK(shader.IsValid(), "Invalid shader for {}: {}", usage, shader.name);
    VEX_CHECK(shader.type == expectedType, "Invalid ShaderType for {} shader {}: {}", usage, shader.name, shader.type);
}

static void ValidateOptionalShader(const std::optional<ShaderView>& shader,
                                   ShaderType expectedType,
                                   std::string_view usage)
{
    if (shader)
    {
        ValidateShader(*shader, expectedType, usage);
    }
}

static void ValidateGraphicsState(const DepthStencilState& depthStencilState,
                                  const ColorBlendState& colorBlendState,
                                  const DynamicState& dynamicState,
                                  const RHIPhysicalDevice& physicalDevice)
{
    VEX_CHECK(!depthStencilState.depthBoundsTestEnabled || physicalDevice.IsFeatureSupported(Feature::DepthBounds),
              "Your GPU does not support depth bounds testing.");
    VEX_CHECK(!colorBlendState.logicOpEnabled || physicalDevice.IsFeatureSupported(Feature::LogicOp),
              "Your GPU does not support logic operations.");
    if (colorBlendState.logicOpEnabled &&
        !physicalDevice.HasCapability(Capability::LogicOpWithIndependentColorWriteMasks))
    {
        for (const ColorBlendState::ColorBlendAttachment& attachment : colorBlendState.attachments)
        {
            VEX_CHECK(attachment.colorWriteMask == colorBlendState.attachments[0].colorWriteMask,
                      "Logic operations require all render targets to use the same color write mask.");
        }
    }

    const DepthStencilState::StencilOpState& front = depthStencilState.front;
    const DepthStencilState::StencilOpState& back = depthStencilState.back;
    VEX_CHECK(physicalDevice.IsFeatureSupported(Feature::IndependentFrontAndBackStencilRef) ||
                  (front.readMask == back.readMask && front.writeMask == back.writeMask),
              "Your GPU does not support independent front and back stencil masks, both masks must be equal.");

    if (!physicalDevice.IsFeatureSupported(Feature::AlphaBlendFactor))
    {
        for (const ColorBlendState::ColorBlendAttachment& attachment : colorBlendState.attachments)
        {
            for (const BlendFactor factor : { attachment.srcColorBlendFactor,
                                              attachment.dstColorBlendFactor,
                                              attachment.srcAlphaBlendFactor,
                                              attachment.dstAlphaBlendFactor })
            {
                VEX_CHECK(factor != BlendFactor::ConstantAlpha && factor != BlendFactor::OneMinusConstantAlpha,
                          "Your GPU does not support alpha blend factors.");
            }
        }
    }
}
} // namespace Validation_Internal

void ValidationUtil::ValidateStaticSamplers(Span<const StaticTextureSampler> staticSamplers)
{
    VEX_CHECK(staticSamplers.size() <= GMaxStaticSamplerCount,
              "Cannot create {} static samplers, the maximum is {}.",
              staticSamplers.size(),
              GMaxStaticSamplerCount);
}

void ValidationUtil::ValidateDrawDesc(const DrawDesc& desc, const RHIPhysicalDevice& physicalDevice)
{
    using namespace Validation_Internal;
    ValidateShader(desc.vertexShader, ShaderType::VertexShader, "vertex");
    ValidateOptionalShader(desc.pixelShader, ShaderType::PixelShader, "pixel");
    VEX_CHECK(!desc.inputAssembly.primitiveRestartEnabled ||
                  desc.inputAssembly.topology == InputTopology::TriangleStrip ||
                  desc.inputAssembly.topology == InputTopology::LineStrip,
              "Primitive restart is only supported with strip topologies.");
    ValidateGraphicsState(desc.depthStencilState, desc.colorBlendState, desc.dynamicState, physicalDevice);
}

void ValidationUtil::ValidateDispatchMeshDesc(const DispatchMeshDesc& desc, const RHIPhysicalDevice& physicalDevice)
{
    using namespace Validation_Internal;
    ValidateShader(desc.meshShader, ShaderType::MeshShader, "mesh");
    ValidateOptionalShader(desc.amplificationShader, ShaderType::AmplificationShader, "amplification");
    ValidateOptionalShader(desc.pixelShader, ShaderType::PixelShader, "pixel");
    ValidateGraphicsState(desc.depthStencilState, desc.colorBlendState, desc.dynamicState, physicalDevice);
}

void ValidationUtil::ValidateStencilReference(u8 frontStencilReference,
                                              u8 backStencilReference,
                                              const RHIPhysicalDevice& physicalDevice)
{
    VEX_CHECK(frontStencilReference == backStencilReference ||
                  physicalDevice.IsFeatureSupported(Feature::IndependentFrontAndBackStencilRef),
              "Your GPU does not support independent front and back stencil references, both references must be "
              "equal.");
}

void ValidationUtil::ValidateComputeShader(const ShaderView& computeShader)
{
    Validation_Internal::ValidateShader(computeShader, ShaderType::ComputeShader, "compute");
}

void ValidationUtil::ValidateRayTracingShaderCollection(const RayTracingShaderCollection& shaderCollection)
{
    using namespace Validation_Internal;
    for (const ShaderView& shader : shaderCollection.rayGenerationShaders)
    {
        ValidateShader(shader, ShaderType::RayGenerationShader, "ray generation");
    }
    for (const ShaderView& shader : shaderCollection.rayMissShaders)
    {
        ValidateShader(shader, ShaderType::RayMissShader, "ray miss");
    }
    for (const HitGroup& hitGroup : shaderCollection.hitGroups)
    {
        ValidateShader(hitGroup.rayClosestHitShader, ShaderType::RayClosestHitShader, "ray closest hit");
        ValidateOptionalShader(hitGroup.rayAnyHitShader, ShaderType::RayAnyHitShader, "ray any hit");
        ValidateOptionalShader(hitGroup.rayIntersectionShader, ShaderType::RayIntersectionShader, "ray intersection");
    }
    for (const ShaderView& shader : shaderCollection.rayCallableShaders)
    {
        ValidateShader(shader, ShaderType::RayCallableShader, "ray callable");
    }
}

} // namespace vex
