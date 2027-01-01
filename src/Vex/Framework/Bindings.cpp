#include "Bindings.h"

#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Utility/Formattable.h>
#include <Vex/Framework/Utility/Validation.h>
#include <VexMacros.h>

namespace vex
{

namespace BindingUtil
{

void ValidateVertexBufferBinding(const VertexBufferBinding& binding)
{
    const BufferDesc& desc = binding.buffer.GetDesc();

    ValidationUtil::ValidateBufferRegion(desc, binding.region);

    const u64 byteSize = binding.region.GetByteSize(desc);
    VEX_CHECK(binding.strideByteSize > 0 && byteSize >= binding.strideByteSize,
              "Invalid binding for vertex buffer \"{}\": The region ({} bytes) must contain at least one vertex, with a "
              "non-zero stride ({} bytes).",
              desc.name,
              byteSize,
              binding.strideByteSize);
}

void ValidateIndexBufferBinding(const IndexBufferBinding& binding)
{
    const auto& buffer = binding.buffer;
    const BufferDesc& desc = buffer.GetDesc();

    ValidationUtil::ValidateBufferRegion(desc, binding.region);

    VEX_CHECK(
        desc.usage.IsSet(BufferUsage::IndexBuffer),
        "Invalid binding for index buffer \"{}\": Buffer must have the usage BufferUsage::IndexBuffer at creation.",
        desc.name);

    VEX_CHECK(binding.format == IndexFormat::U16 || binding.format == IndexFormat::U32,
              "Invalid binding for index buffer \"{}\": Buffer must have a valid index format (u16 or u32).",
              desc.name);
}

} // namespace BindingUtil

Span<const byte> ConstantBinding::GetDataChecked(u32 maxLocalConstantsByteSize) const
{
    VEX_CHECK(data.size_bytes() <= maxLocalConstantsByteSize,
              "Cannot pass in more bytes as local constants versus what your platform allows. You passed in {} "
              "bytes, your graphics API allows for {} bytes.",
              data.size_bytes(),
              maxLocalConstantsByteSize);
    return data;
}

IndexBufferBinding IndexBufferBinding::Create(const Buffer& buffer,
                                              IndexFormat format,
                                              u64 firstElement,
                                              std::optional<u64> elementCount)
{
    return {
        .buffer = buffer,
        .region =
            BufferRegion{
                .byteOffset = firstElement * (std::to_underlying(format) / 8),
                .byteSize = elementCount ? *elementCount * (std::to_underlying(format) / 8) : GBufferWholeSize,
            },
        .format = format,
    };
}

} // namespace vex
