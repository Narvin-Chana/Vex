#pragma once

#include <array>
#include <optional>
#include <string>

#include <Vex/Core/Formats.h>
#include <Vex/Core/Resource.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Core/Utility/Handle.h>
#include <Vex/Core/Utility/Hash.h>

namespace vex
{

enum class TextureType : u8
{
    Texture2D,
    TextureCube,
    Texture3D,
};

// Used for views (eg: a cubemap can either be interpreted as a 6 slice Texture2DArray or a TextureCube).
enum class TextureViewType : u8
{
    Texture2D,
    Texture2DArray,
    TextureCube,
    TextureCubeArray,
    Texture3D,
};

// clang-format off

enum class TextureUsage : u8
{
    None            = 0,
    ShaderRead      = 1 << 0, // SRV in DX12, Sampled/Combined Image in Vulkan
    ShaderReadWrite = 1 << 1, // UAV in DX12, Storage Image in Vulkan
    RenderTarget    = 1 << 2, // RTV in DX12, Color Attachment in Vulkan
    DepthStencil    = 1 << 3, // DSV in DX12, Depth/Stencil Attachment in Vulkan
};
VEX_ENUM_FLAG_BITS(TextureUsage);

// clang-format on

enum class TextureBindingUsage : u8
{
    // Equivalent to SRV in DX12, used as Texture<type> in shaders.
    ShaderRead = std::to_underlying(TextureUsage::ShaderRead),
    // Equivalent to UAV in DX12, used as RWTexture<type> in shaders.
    ShaderReadWrite = std::to_underlying(TextureUsage::ShaderReadWrite),
};

// clang-format off

enum class TextureAspect : u8
{
    None = 0, // Invalid in most cases
    Color = 1 << 0,
    Depth = 1 << 1,
    Stencil = 1 << 2,
    // All will use all appropriate aspects. Needed for default initialized subresources (color is not valid for depth/stencil and vice versa).
    All = Color | Depth | Stencil,
};
VEX_ENUM_FLAG_BITS(TextureAspect);

// clang-format on

struct TextureClearValue
{
    std::array<float, 4> color{ 0, 0, 0, 0 };
    float depth = 0;
    u8 stencil = 0;

    constexpr bool operator==(const TextureClearValue&) const = default;
};

inline constexpr u8 GTextureCubeFaceCount = 6U;

struct TextureDesc
{
    std::string name;
    TextureType type;
    TextureFormat format;
    u32 width = 1, height = 1, depthOrSliceCount = 1;
    u16 mips = 1;
    Flags<TextureUsage> usage = TextureUsage::ShaderRead;
    TextureClearValue clearValue;
    ResourceMemoryLocality memoryLocality = ResourceMemoryLocality::GPUOnly;

    constexpr bool operator==(const TextureDesc&) const = default;

    [[nodiscard]] u32 GetDepth() const
    {
        return type == TextureType::Texture3D ? depthOrSliceCount : 1;
    }
    [[nodiscard]] u32 GetSliceCount() const
    {
        if (type == TextureType::Texture3D)
        {
            return 1;
        }

        u32 sliceCount = depthOrSliceCount;
        if (type == TextureType::TextureCube)
        {
            // Cubemaps are just a Texture2DArray with an array size which is a multiple of 6.
            sliceCount *= GTextureCubeFaceCount;
        }
        return sliceCount;
    }
    [[nodiscard]] u32 GetPlaneCount() const
    {
        return FormatUtil::GetPlaneCount(format);
    }

    // Helpers to create a texture description.

    static TextureDesc CreateTexture2DDesc(std::string name,
                                           TextureFormat format,
                                           u32 width,
                                           u32 height,
                                           u16 mips = 1,
                                           Flags<TextureUsage> usage = TextureUsage::ShaderRead,
                                           TextureClearValue clearValue = {},
                                           ResourceMemoryLocality memoryLocality = ResourceMemoryLocality::GPUOnly);

    static TextureDesc CreateTexture2DArrayDesc(
        std::string name,
        TextureFormat format,
        u32 width,
        u32 height,
        u32 arraySize,
        u16 mips = 1,
        Flags<TextureUsage> usage = TextureUsage::ShaderRead,
        TextureClearValue clearValue = {},
        ResourceMemoryLocality memoryLocality = ResourceMemoryLocality::GPUOnly);

    static TextureDesc CreateTextureCubeDesc(std::string name,
                                             TextureFormat format,
                                             u32 faceSize,
                                             u16 mips = 1,
                                             Flags<TextureUsage> usage = TextureUsage::ShaderRead,
                                             TextureClearValue clearValue = {},
                                             ResourceMemoryLocality memoryLocality = ResourceMemoryLocality::GPUOnly);

    static TextureDesc CreateTextureCubeArrayDesc(
        std::string name,
        TextureFormat format,
        u32 faceSize,
        u32 arraySize,
        u16 mips = 1,
        Flags<TextureUsage> usage = TextureUsage::ShaderRead,
        TextureClearValue clearValue = {},
        ResourceMemoryLocality memoryLocality = ResourceMemoryLocality::GPUOnly);

    static TextureDesc CreateTexture3DDesc(std::string name,
                                           TextureFormat format,
                                           u32 width,
                                           u32 height,
                                           u32 depth,
                                           u16 mips = 1,
                                           Flags<TextureUsage> usage = TextureUsage::ShaderRead,
                                           TextureClearValue clearValue = {},
                                           ResourceMemoryLocality memoryLocality = ResourceMemoryLocality::GPUOnly);
};

// Strongly defined type represents a texture.
// We use a struct (instead of a typedef/using) to enforce compile-time correctness of handles.
struct TextureHandle : Handle64<TextureHandle>
{
};

inline constexpr TextureHandle GInvalidTextureHandle{};

struct Texture final
{
    TextureHandle handle;
    TextureDesc desc;

    constexpr bool operator==(const Texture& other) const
    {
        return handle == other.handle;
    }
};

struct TextureHandleHash
{
    size_t operator()(const Texture& texture) const noexcept
    {
        return std::hash<TextureHandle>{}(texture.handle);
    }
};

inline constexpr u32 GTextureExtentMax = ~static_cast<u32>(0);

struct TextureExtent3D
{
    u32 width = GTextureExtentMax;
    u32 height = GTextureExtentMax;
    u32 depth = GTextureExtentMax;

    u32 GetWidth(const TextureDesc& desc, u16 mipIndex) const;
    u32 GetHeight(const TextureDesc& desc, u16 mipIndex) const;
    u32 GetDepth(const TextureDesc& desc, u16 mipIndex) const;

    constexpr bool operator==(const TextureExtent3D&) const = default;
};

struct TextureOffset3D
{
    u32 x = 0;
    u32 y = 0;
    u32 z = 0;

    constexpr bool operator==(const TextureOffset3D&) const = default;
};

inline constexpr u16 GTextureAllMips = ~static_cast<u16>(0);
inline constexpr u32 GTextureAllSlices = ~static_cast<u32>(0);

inline constexpr u32 GTextureClearRectMax = ~static_cast<u32>(0);

struct TextureClearRect
{
    i32 offsetX = 0, offsetY = 0;
    u32 extentX = GTextureClearRectMax, extentY = GTextureClearRectMax;

    u32 GetExtentX(const TextureDesc& desc, u16 mip) const;
    u32 GetExtentY(const TextureDesc& desc, u16 mip) const;

    constexpr bool operator==(const TextureClearRect&) const = default;
};

struct TextureSubresource
{
    u16 startMip = 0;
    u16 mipCount = GTextureAllMips;
    u32 startSlice = 0;
    u32 sliceCount = GTextureAllSlices;
    // Refers to the plane in DX12 and the aspect mask in Vulkan
    Flags<TextureAspect> aspect = TextureAspect::All;

    [[nodiscard]] bool IsFullResource(const TextureDesc& desc) const;
    // Returns a copy with GTextureAllMips/GTextureAllSlices and TextureAspect::All replaced with concrete values.
    [[nodiscard]] TextureSubresource Resolve(const TextureDesc& desc) const;

    u16 GetMipCount(const TextureDesc& desc) const;
    u32 GetSliceCount(const TextureDesc& desc) const;
    u32 GetStartPlane() const;
    u32 GetPlaneCount(const TextureDesc& desc) const;
    Flags<TextureAspect> GetAspect(const TextureDesc& desc) const;
    TextureAspect GetSingleAspect(const TextureDesc& desc) const;
    static Flags<TextureAspect> GetDefaultAspect(const TextureDesc& desc);

    constexpr bool operator==(const TextureSubresource&) const = default;
};

struct TextureRegion
{
    TextureSubresource subresource;
    TextureOffset3D offset;
    TextureExtent3D extent;

    [[nodiscard]] std::tuple<u32, u32, u32> GetExtents(const TextureDesc& desc, u16 mip) const;

    constexpr bool operator==(const TextureRegion&) const = default;

    // The entirety of the texture (all mips and all slices).
    static TextureRegion AllMips(Flags<TextureAspect> aspect = TextureAspect::All);
    // The entirety of a single mip (one mip and all slices).
    static TextureRegion SingleMip(u16 mipIndex, Flags<TextureAspect> aspect = TextureAspect::All);
};

struct TextureCopyDesc
{
    TextureRegion srcRegion;
    TextureRegion dstRegion;

    constexpr bool operator==(const TextureCopyDesc&) const = default;
};

struct TextureBinding;

struct TextureUtil
{
    static constexpr u64 RowPitchAlignment = 256;
    static constexpr u64 MipAlignment = 512;
    static constexpr u64 SliceAlignment = 512;

    static u32 GetSubresourceIndex(const TextureDesc& desc, u16 mip, u32 slice, u32 plane);

    static std::tuple<u32, u32, u32> GetMipSize(const TextureDesc& desc, u32 mip);
    static TextureViewType ResolveViewType(const TextureDesc& desc,
                                           const TextureSubresource& resolvedSubresource,
                                           TextureUsage usage,
                                           std::optional<TextureViewType> viewTypeOverride = std::nullopt);

    // This provides the correct format on which the data should be interpreted when copying data from and to a texture.
    // This applies mostly to depth/stencil formats that are read separately from their original format. (It applies to
    // any multi planar format)
    static TextureFormat GetCopyFormat(TextureFormat format, TextureAspect aspect);
    static void ValidateTextureDescription(const TextureDesc& desc);
    static float GetPixelByteSizeFromFormat(TextureFormat format);

    static u32 TextureAspectToPlaneIndex(TextureAspect aspect);
    static Flags<TextureAspect> PlaneStartCountToTextureAspect(TextureFormat format, u32 startPlane, u32 planeCount);

    static u64 ComputeAlignedUploadBufferByteSize(const TextureDesc& desc, Span<const TextureRegion> uploadRegions);
    static u64 ComputePackedTextureDataByteSize(const TextureDesc& desc, Span<const TextureRegion> uploadRegions);

    static bool IsBindingUsageCompatibleWithUsage(Flags<TextureUsage> usages, TextureBindingUsage bindingUsage);

    template <class Func>
    static void ForEachSubresourceIndices(const TextureSubresource& subresource, const TextureDesc& desc, Func&& func)
    {
        for (u16 mip = subresource.startMip; mip < subresource.startMip + subresource.GetMipCount(desc); ++mip)
        {
            for (u32 slice = subresource.startSlice; slice < subresource.startSlice + subresource.GetSliceCount(desc);
                 ++slice)
            {
                for (u32 plane = subresource.GetStartPlane();
                     plane < subresource.GetStartPlane() + subresource.GetPlaneCount(desc);
                     ++plane)
                {
                    func(mip, slice, plane);
                }
            }
        }
    }

    static void ValidateSubresource(const TextureDesc& desc, const TextureSubresource& subresource);
    static void ValidateRegion(const TextureDesc& desc, const TextureRegion& region);
    static void ValidateCopyDesc(const TextureDesc& srcDesc,
                                 const TextureDesc& dstDesc,
                                 const TextureCopyDesc& copyDesc);
    static void ValidateCompatibleTextureDescs(const TextureDesc& srcDesc, const TextureDesc& dstDesc);
    static void ValidateTextureClear(const TextureDesc& desc,
                                     const TextureSubresource& subresource,
                                     Span<const TextureClearRect> clearRects);
};

} // namespace vex

// clang-format off

VEX_MAKE_HASHABLE(vex::TextureSubresource,
    VEX_HASH_COMBINE(seed, obj.startMip);
    VEX_HASH_COMBINE(seed, obj.mipCount);
    VEX_HASH_COMBINE(seed, obj.startSlice);
    VEX_HASH_COMBINE(seed, obj.sliceCount);
    VEX_HASH_COMBINE(seed, obj.aspect);
);

// clang-format on
