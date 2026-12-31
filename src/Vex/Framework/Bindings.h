#pragma once

#include <optional>

#include <Vex/Core/Buffer.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Concepts.h>
#include <Vex/Framework/ResourceHandles.h>
#include <VexMacros.h>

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

struct VertexBufferBinding
{
    // The buffer to bind.
    Buffer buffer;
    // Region of the vertex buffer to bind.
    BufferRegion region;
    // Size of a vertex in bytes.
    u32 strideByteSize = 0;
};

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

namespace BindingUtil
{

void ValidateVertexBufferBinding(const VertexBufferBinding& binding);
void ValidateIndexBufferBinding(const IndexBufferBinding& binding);

} // namespace BindingUtil

} // namespace vex