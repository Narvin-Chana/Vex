#pragma once

#include <optional>
#include <tuple>

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Hash.h>

namespace vex
{

struct TextureViewDesc
{
    TextureViewType viewType = TextureViewType::Texture2D;
    TextureFormat format = TextureFormat::UNKNOWN;
    bool isSRGB = false;
    TextureUsage usage = TextureUsage::None;
    TextureSubresource subresource;
    // Only used by depth stencil views.
    bool readOnlyDepth = false;
    bool readOnlyStencil = false;

    constexpr bool operator==(const TextureViewDesc&) const = default;

    // Resolves the subresource (replaces sentinel values with the actual value).
    // Validates and determines the final API-agnostic view type to use.
    static TextureViewDesc Create(const TextureDesc& desc,
                                  const TextureSubresource& subresource,
                                  TextureUsage usage,
                                  bool isSRGB = false,
                                  std::optional<TextureViewType> viewTypeOverride = std::nullopt)
    {
        TextureSubresource resolved = subresource.Resolve(desc);
        // The slices of a 3D render target are the depth slices of its mip.
        if (desc.type == TextureType::Texture3D && usage == TextureUsage::RenderTarget &&
            subresource.sliceCount == GTextureAllSlices)
        {
            const u32 mipDepth = std::get<2>(TextureUtil::GetMipSize(desc, resolved.startMip));
            resolved.sliceCount = mipDepth - resolved.startSlice;
        }
        // Shader views can only address a single plane.
        if (usage == TextureUsage::ShaderRead || usage == TextureUsage::ShaderReadWrite)
        {
            resolved.aspect = subresource.GetSingleAspect(desc);
        }
        return {
            .viewType = TextureUtil::ResolveViewType(desc, resolved, usage, viewTypeOverride),
            .format = desc.format,
            .isSRGB = isSRGB,
            .usage = usage,
            .subresource = resolved,
        };
    }
};

struct BufferViewDesc
{
    BufferBindingUsage usage = BufferBindingUsage::Invalid;
    BufferRegion region;
    u32 strideByteSize = 0;
    bool isAccelerationStructure = false;

    constexpr bool operator==(const BufferViewDesc&) const = default;

    u32 GetElementStride() const
    {
        switch (usage)
        {
        case BufferBindingUsage::StructuredBuffer:
        case BufferBindingUsage::RWStructuredBuffer:
            return strideByteSize;
        case BufferBindingUsage::ByteAddressBuffer:
        case BufferBindingUsage::RWByteAddressBuffer:
            return 4;
        default:
            break;
        }
        VEX_ASSERT(strideByteSize != 0);
        return strideByteSize;
    }

    u64 GetFirstElement() const
    {
        if (usage == BufferBindingUsage::UniformBuffer)
        {
            return 0;
        }

        return region.byteOffset / GetElementStride();
    }

    u64 GetElementCount(const BufferDesc& desc) const
    {
        if (usage == BufferBindingUsage::UniformBuffer)
        {
            return 1;
        }

        return region.GetByteSize(desc) / GetElementStride();
    }
};

} // namespace vex

// clang-format off
VEX_MAKE_HASHABLE(vex::TextureViewDesc,
    VEX_HASH_COMBINE(seed, obj.viewType);
    VEX_HASH_COMBINE(seed, obj.format);
    VEX_HASH_COMBINE(seed, obj.isSRGB);
    VEX_HASH_COMBINE(seed, obj.usage);
    VEX_HASH_COMBINE(seed, obj.subresource);
    VEX_HASH_COMBINE(seed, obj.readOnlyDepth);
    VEX_HASH_COMBINE(seed, obj.readOnlyStencil);
);

VEX_MAKE_HASHABLE(vex::BufferViewDesc,
    VEX_HASH_COMBINE(seed, obj.usage);
    VEX_HASH_COMBINE(seed, obj.region);
    VEX_HASH_COMBINE(seed, obj.strideByteSize);
    VEX_HASH_COMBINE(seed, obj.isAccelerationStructure);
);
// clang-format on
