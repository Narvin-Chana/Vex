#pragma once

#include <optional>

#include <Vex/Core/Containers/InlineVector.h>
#include <Vex/Core/Utility/Hash.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/Buffer.h>
#include <Vex/RHI/GraphicsPipeline.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/Texture.h>

namespace vex
{

struct TextureViewDesc
{
    TextureViewType viewType = TextureViewType::Texture2D;
    TextureFormat format = TextureFormat::UNKNOWN;
    bool isSRGB = false;
    TextureUsage usage = TextureUsage::None;
    TextureSubresource subresource;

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

struct IndexBufferViewDesc
{
    BufferRegion region;
    IndexFormat format = IndexFormat::U32;
};

// clang-format off
struct RHIRenderTargetView  { NonNullPtr<RHITexture> texture; TextureViewDesc view; };
struct RHIDepthStencilView  { NonNullPtr<RHITexture> texture; TextureViewDesc view; };
struct RHITextureView       { NonNullPtr<RHITexture> texture; TextureViewDesc view; };
struct RHIBufferView        { NonNullPtr<RHIBuffer> buffer; BufferViewDesc view; };
struct RHIIndexBufferView   { NonNullPtr<RHIBuffer> buffer; IndexBufferViewDesc view; };
// clang-format on

struct RHIDrawResources
{
    InlineVector<RHIRenderTargetView, GMaxSimultaneousRenderTargetCount> renderTargets;
    std::optional<RHIDepthStencilView> depthStencil = std::nullopt;
};

} // namespace vex

// clang-format off
VEX_MAKE_HASHABLE(vex::TextureViewDesc,
    VEX_HASH_COMBINE(seed, obj.viewType);
    VEX_HASH_COMBINE(seed, obj.format);
    VEX_HASH_COMBINE(seed, obj.isSRGB);
    VEX_HASH_COMBINE(seed, obj.usage);
    VEX_HASH_COMBINE(seed, obj.subresource);
);

VEX_MAKE_HASHABLE(vex::BufferViewDesc,
    VEX_HASH_COMBINE(seed, obj.usage);
    VEX_HASH_COMBINE(seed, obj.region);
    VEX_HASH_COMBINE(seed, obj.strideByteSize);
    VEX_HASH_COMBINE(seed, obj.isAccelerationStructure);
);
// clang-format on
