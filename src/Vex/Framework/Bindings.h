#pragma once

#include <optional>
#include <variant>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/Buffer.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/RenderingOps.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Concepts.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Framework/ResourceHandles.h>
#include <VexMacros.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex
{

struct ConstantBinding
{
    constexpr ConstantBinding() = default;

    // Construct from raw ptr and size.
    constexpr explicit ConstantBinding(const void* data, Span<const byte>::size_type size)
        : data{ static_cast<const byte*>(data), size }
    {
        VEX_ASSERT(
            size <= GMaxTheoreticalLocalConstantsByteSize,
            "Size cannot surpass the max theoretical limit for local constants as defined by your graphics api.");
    }

    // Construct from vex::Span.
    template <typename T, std::size_t N>
        requires(sizeof(T) <= GMaxTheoreticalLocalConstantsByteSize)
    explicit ConstantBinding(Span<T, N> data)
        : data(std::as_bytes(data))
    {
    }

    // Construct from std::span.
    template <typename T, std::size_t N>
        requires(sizeof(T) <= GMaxTheoreticalLocalConstantsByteSize)
    explicit ConstantBinding(std::span<T, N> data)
        : data(std::as_bytes(data))
    {
    }

    // Construct constant binding from any non-container T.
    // This constructor's concepts are here to avoid taking in a container, and thus polluting constant data with the
    // container's data (eg: a vector's size/capacity).
    template <typename T>
        requires(sizeof(T) <= GMaxTheoreticalLocalConstantsByteSize and not IsContainer<T> and
                 std::is_trivially_copyable_v<T>)
    explicit ConstantBinding(const T& data)
        : ConstantBinding(static_cast<const void*>(&data), sizeof(T))
    {
    }

    [[nodiscard]] constexpr bool IsValid() const
    {
        return !data.empty();
    }

    Span<const byte> GetDataChecked(u32 maxLocalConstantsByteSize) const;

    Span<const byte> data;
};

struct BufferBinding
{
    // The buffer to bind
    Buffer buffer;
    // The usage to use in this binding. Needs to be part of the usages of the buffer description.
    BufferBindingUsage usage = BufferBindingUsage::Invalid;
    // Byte region to bind, defaults to the entire buffer.
    // Note for the offset field:
    //  - When using UniformBuffer usage the offset must be a multiple of 256 bytes
    //  - When using (RW)ByteAddressBuffer usage the offset must be a multiple of 16 bytes.
    // Note for the byteSize field:
    //  - When using (RW)ByteAddressBuffer usage the range must be a multiple of 16 bytes
    BufferRegion region;
    // Stride of the buffer in bytes, required to be non-zero when using (RW)StructuredBuffer usage.
    u32 strideByteSize = 0;

    // firstElement and elementCount represent strideByteSize multiples on the buffer
    static BufferBinding CreateStructured(const Buffer& buffer,
                                          u32 strideByteSize,
                                          u64 firstElement = 0,
                                          std::optional<u64> elementCount = {});

    template <class T>
    static BufferBinding CreateStructured(const Buffer& buffer,
                                          u64 firstElement = 0,
                                          std::optional<u64> elementCount = {});

    // firstElement and elementCount represent strideByteSize multiples on the buffer
    static BufferBinding CreateRWStructured(const Buffer& buffer,
                                            u32 strideByteSize,
                                            u64 firstElement = 0,
                                            std::optional<u64> elementCount = {});
    template <class T>
    static BufferBinding CreateRWStructured(const Buffer& buffer,
                                            u64 firstElement = 0,
                                            std::optional<u64> elementCount = {});

    // First element and element count represent 16 byte elements on the ByteAddressBuffer
    // example: FirstElement = 1, ElementCount = 10 represents a view on bytes [16, 176] in the buffer
    // example: FirstElement = 0, ElementCount = 2 represents a view on bytes [0, 32] in the buffer
    static BufferBinding CreateByteAddress(const Buffer& buffer,
                                           u64 firstElement = 0,
                                           std::optional<u64> elementCount = {});

    static BufferBinding CreateRWByteAddress(const Buffer& buffer,
                                             u64 firstElement = 0,
                                             std::optional<u64> elementCount = {});

    // offsetByteSize must be a multiple of 256 bytes.
    static BufferBinding CreateUniform(const Buffer& buffer,
                                       u64 offsetByteSize = 0,
                                       std::optional<u64> rangeByteSize = {});
};

template <class T>
BufferBinding BufferBinding::CreateStructured(const Buffer& buffer, u64 firstElement, std::optional<u64> elementCount)
{
    static_assert(sizeof(T) <= std::numeric_limits<u32>::max(), "Type must be smaller than MAX_U32.");
    return CreateStructured(buffer, static_cast<u32>(sizeof(T)), firstElement, elementCount);
}

template <class T>
BufferBinding BufferBinding::CreateRWStructured(const Buffer& buffer, u64 firstElement, std::optional<u64> elementCount)
{
    static_assert(sizeof(T) <= std::numeric_limits<u32>::max(), "Type must be smaller than MAX_U32.");
    return CreateRWStructured(buffer, static_cast<u32>(sizeof(T)), firstElement, elementCount);
}

struct IndexBufferBinding
{
    // The buffer to bind.
    Buffer buffer;
    // Region of the index buffer to bind.
    BufferRegion region;
    // Format of the index.
    IndexFormat format = IndexFormat::U32;

    static IndexBufferBinding Create(const Buffer& buffer,
                                     IndexFormat format,
                                     u64 firstElement = 0,
                                     std::optional<u64> elementCount = std::nullopt);
    template <class T>
        requires std::is_integral_v<T>
    static IndexBufferBinding Create(const Buffer& buffer,
                                     u64 firstElement = 0,
                                     std::optional<u64> elementCount = std::nullopt);
};

template <class T>
    requires std::is_integral_v<T>
IndexBufferBinding IndexBufferBinding::Create(const Buffer& buffer, u64 firstElement, std::optional<u64> elementCount)
{
    static_assert(sizeof(T) == sizeof(u16) || sizeof(T) == sizeof(u32), "Type must be a supported index type.");
    return Create(buffer, static_cast<IndexFormat>(sizeof(T) * 8), firstElement, elementCount);
}

struct TextureBinding
{
    // The texture to bind.
    Texture texture;
    // The usage of the texture.
    TextureBindingUsage usage = TextureBindingUsage::ShaderRead;
    // Determines if the texture should be sampled as an SRGB format (will NOT work with ShaderReadWrite usage).
    bool isSRGB = false;
    // Subresource of the texture, defaults to all mips and all slices (so the entirety of the resource).
    TextureSubresource subresource;
    // Force view type of the texture to another type (eg: TextureCube to Texture2DArray (or Texture2D if only one slice
    // in subresource)).
    std::optional<TextureViewType> viewTypeOverride = std::nullopt;
};

struct RenderTargetBinding
{
    // The texture to bind.
    Texture texture;
    // Which mip to write-to.
    u16 mip = 0;
    // Offset to apply to the start depth/slice (depends on if the texture is 2DArray/Cube/CubeArray or 3D).
    u32 startDepthSlice = 0;
    // Number of depth/slices to bind.
    u32 depthSliceCount = 1;
    // Determines if the render target output should use the hardware SRGB format.
    bool isSRGB = false;
    // Determines what operation to apply when loading the render target.
    LoadOp loadOp = LoadOp::Load;
    // Determines what operation to apply when storing the rendered data.
    StoreOp storeOp = StoreOp::Store;
    // Value used by LoadOp::Clear, defaults to the clear value of the texture.
    std::optional<TextureClearValue> clearValue;

    // Returns the subresource to use for barrier purposes.
    TextureSubresource GetSubresourceForBarrier() const;
};

struct DepthStencilBinding
{
    // The texture to bind.
    Texture texture;
    // Which mip to write-to.
    u16 mip = 0;
    // Offset to apply to the start depth/slice (depends on if the texture is 2DArray/Cube/CubeArray or 3D).
    u32 startDepthSlice = 0;
    // Number of depth/slices to bind.
    u32 depthSliceCount = 1;
    // Which depth-stencil aspects to bind.
    Flags<TextureAspect> aspect = TextureAspect::All;
    // Determines what operations to apply when loading the depth.
    LoadOp depthLoadOp = LoadOp::Load;
    // Determines what operations to apply when storing the depth.
    StoreOp depthStoreOp = StoreOp::Store;
    // Determines what operations to apply when loading the stencil, ignored if the format has no stencil.
    LoadOp stencilLoadOp = LoadOp::Load;
    // Determines what operations to apply when storing the stencil, ignored if the format has no stencil.
    StoreOp stencilStoreOp = StoreOp::Store;
    // Determines if depth is read-only.
    bool readOnlyDepth = false;
    // Determines if the stencil is read-only.
    bool readOnlyStencil = false;
    // Value used by LoadOp::Clear, if not specified defaults to the clear value of the texture.
    std::optional<TextureClearValue> clearValue;

    // Returns the subresource to use for barrier purposes.
    TextureSubresource GetSubresourceForBarrier() const;
};

using AccelerationStructureBinding = AccelerationStructure;

struct ResourceBinding
{
    ResourceBinding(const TextureBinding& binding)
        : binding{ binding }
    {
    }
    ResourceBinding(const BufferBinding& binding)
        : binding{ binding }
    {
    }
    ResourceBinding(const AccelerationStructureBinding& binding)
        : binding{ binding }
    {
    }

    std::variant<TextureBinding, BufferBinding, AccelerationStructureBinding> binding;

    [[nodiscard]] bool IsTexture() const
    {
        return std::holds_alternative<TextureBinding>(binding);
    }
    [[nodiscard]] const TextureBinding& GetTextureBinding() const
    {
        return std::get<TextureBinding>(binding);
    }

    [[nodiscard]] bool IsBuffer() const
    {
        return std::holds_alternative<BufferBinding>(binding);
    }
    [[nodiscard]] const BufferBinding& GetBufferBinding() const
    {
        return std::get<BufferBinding>(binding);
    }

    [[nodiscard]] bool IsAccelerationStructure() const
    {
        return std::holds_alternative<AccelerationStructureBinding>(binding);
    }
    [[nodiscard]] const AccelerationStructureBinding& GetAccelerationStructureBinding() const
    {
        return std::get<AccelerationStructureBinding>(binding);
    }
};

struct RenderingDesc
{
    // Which textures to render to.
    Span<const RenderTargetBinding> renderTargets;
    // Depth(-stencil) buffer to use for depth testing (optional).
    const DepthStencilBinding* depthStencil = nullptr;
};

namespace BindingUtil
{

void ValidateIndexBufferBinding(const IndexBufferBinding& binding);
void ValidateRenderTargetBinding(const RenderTargetBinding& binding);
void ValidateDepthStencilBinding(const DepthStencilBinding& binding);
void ValidateRenderingDesc(const RenderingDesc& renderingDesc);

} // namespace BindingUtil

} // namespace vex