#pragma once

#include <functional>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/Buffer.h>
#include <Vex/Core/Texture.h>
#include <Vex/Core/Utility/Handle.h>
#include <Vex/Core/Utility/Hash.h>

namespace vex
{
struct BufferViewDesc;
struct TextureViewDesc;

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

    // Return a bindless handle to a view of the whole buffer, structured views can start at a later element.
    [[nodiscard]] BindlessHandle GetBindlessUniform() const;
    [[nodiscard]] BindlessHandle GetBindlessByteAddress() const;
    [[nodiscard]] BindlessHandle GetBindlessRWByteAddress() const;
    template <class T>
    [[nodiscard]] BindlessHandle GetBindlessStructured(u64 firstElement = 0) const;
    template <class T>
    [[nodiscard]] BindlessHandle GetBindlessRWStructured(u64 firstElement = 0) const;

    // Returns a bindless handle to the specified view.
    [[nodiscard]] BindlessHandle GetBindlessView(const BufferViewDesc& viewDesc) const;

    constexpr bool operator==(const Buffer& other) const
    {
        return handle == other.handle;
    }

private:
    [[nodiscard]] BindlessHandle GetBindlessStructured(BufferBindingUsage usage,
                                                       u32 strideByteSize,
                                                       u64 firstElement) const;
};

template <class T>
BindlessHandle Buffer::GetBindlessStructured(u64 firstElement) const
{
    return GetBindlessStructured(BufferBindingUsage::StructuredBuffer, sizeof(T), firstElement);
}

template <class T>
BindlessHandle Buffer::GetBindlessRWStructured(u64 firstElement) const
{
    return GetBindlessStructured(BufferBindingUsage::RWStructuredBuffer, sizeof(T), firstElement);
}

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

    // Returns a bindless handle to a ShaderRead (SRV) view of the resource (all mips and mip offset 0, all slices and
    // slice offset 0).
    [[nodiscard]] BindlessHandle GetBindlessRead(bool isSRGB = false) const;

    // Returns a bindless handle to a ShaderReadWrite (UAV) view of the resource (mip 0 only, all slices).
    [[nodiscard]] BindlessHandle GetBindlessReadWrite() const;

    // Returns a bindless handle to the specified view.
    [[nodiscard]] BindlessHandle GetBindlessView(const TextureViewDesc& viewDesc) const;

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

    // Returns a bindless handle to the top level acceleration structure, only available once BuildTLAS was called.
    [[nodiscard]] BindlessHandle GetBindlessRead() const;

    constexpr bool operator==(const AccelerationStructure&) const = default;
};

} // namespace vex

// clang-format off

VEX_MAKE_HASHABLE(vex::AccelerationStructure,
    VEX_HASH_COMBINE(seed, obj.handle);
);

// clang-format on
