#pragma once

#include <cstddef>
#include <cstdint>

namespace vex
{

using byte = std::byte;
using u8 = uint8_t;
using u16 = uint16_t;
using u32 = uint32_t;
using u64 = uint64_t;

using i8 = int8_t;
using i16 = int16_t;
using i32 = int32_t;
using i64 = int64_t;

// DX12 always has a root constants limit of 256 bytes. Vulkan's minimum is 128 and depends on the device, but we cannot
// go higher than the max that DX12 allows for.
// TODO(https://trello.com/c/pJjvtq7N): Implement VK_EXT_descriptor_heap to increase push constants size and align
// Vulkan better with DX12.
inline constexpr u64 GMaxTheoreticalLocalConstantsByteSize = 256;

} // namespace vex