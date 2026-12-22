#pragma once

#include <functional>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/Buffer.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Utility/Handle.h>
#include <Vex/Core/Utility/Hash.h>

namespace vex
{

// Strongly defined type represents a buffer.
// We use a struct (instead of a typedef/using) to enforce compile-time correctness of handles.
struct BufferHandle : Handle64<BufferHandle>
{
};

inline constexpr BufferHandle GInvalidBufferHandle{};

struct Buffer final
{
    BufferHandle handle;

    [[nodiscard]] const BufferDesc& GetDesc() const;
    constexpr bool operator==(const Buffer& other) const
    {
        return handle == other.handle;
    }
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

    [[nodiscard]] const TextureDesc& GetDesc() const;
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

struct AccelerationStructureHandle : Handle64<AccelerationStructureHandle>
{
};

inline constexpr AccelerationStructureHandle GInvalidASHandle{};

struct AccelerationStructure
{
    AccelerationStructureHandle handle;

    [[nodiscard]] const AccelerationStructureDesc& GetDesc() const;
    constexpr bool operator==(const AccelerationStructure&) const = default;
};

} // namespace vex

// clang-format off

VEX_MAKE_HASHABLE(vex::AccelerationStructure,
    VEX_HASH_COMBINE(seed, obj.handle);
);

// clang-format on
