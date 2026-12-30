#include "ResourceHandles.h"

#include <Vex/Framework/Graphics.h>
#include <Vex/Framework/Utility/Validation.h>

#include <Vex/RHI/RHIAccelerationStructure.h>
#include <Vex/RHI/RHIBuffer.h>
#include <Vex/RHI/RHIBufferView.h>
#include <Vex/RHI/RHITexture.h>
#include <Vex/RHI/RHITextureView.h>

namespace vex
{

extern Graphics* GGraphics;

const BufferDesc& Buffer::GetDesc() const
{
    return GGraphics->GetRHIBuffer(handle).GetDesc();
}

BindlessHandle Buffer::GetBindlessUniform() const
{
    return GetBindlessView(BufferViewDesc{ .usage = BufferBindingUsage::UniformBuffer });
}

BindlessHandle Buffer::GetBindlessByteAddress() const
{
    return GetBindlessView(BufferViewDesc{ .usage = BufferBindingUsage::ByteAddressBuffer });
}

BindlessHandle Buffer::GetBindlessRWByteAddress() const
{
    return GetBindlessView(BufferViewDesc{ .usage = BufferBindingUsage::RWByteAddressBuffer });
}

BindlessHandle Buffer::GetBindlessStructured(BufferBindingUsage usage, u32 strideByteSize, u64 firstElement) const
{
    return GetBindlessView(BufferViewDesc{
        .usage = usage,
        .region = { .byteOffset = firstElement * strideByteSize },
        .strideByteSize = strideByteSize,
    });
}

BindlessHandle Buffer::GetBindlessView(const BufferViewDesc& viewDesc) const
{
    if (!handle.IsValid())
    {
        return {};
    }
    return GGraphics->GetRHIView(handle, viewDesc).GetBindlessHandle();
}

const TextureDesc& Texture::GetDesc() const
{
    return GGraphics->GetRHITexture(handle).GetDesc();
}

BindlessHandle Texture::GetBindlessRead(bool isSRGB) const
{
    if (!handle.IsValid())
    {
        return {};
    }
    const auto& entry = GGraphics->textureRegistry[handle];
    const BindlessHandle bindlessHandle = isSRGB ? entry.shaderReadSRGB : entry.shaderRead;
    if (!bindlessHandle.IsValid())
    {
        ValidationUtil::ValidateTextureShaderView(GetDesc(), TextureUsage::ShaderRead, isSRGB);
    }
    return bindlessHandle;
}

BindlessHandle Texture::GetBindlessReadWrite() const
{
    if (!handle.IsValid())
    {
        return {};
    }
    const BindlessHandle bindlessHandle = GGraphics->textureRegistry[handle].shaderReadWrite;
    if (!bindlessHandle.IsValid())
    {
        ValidationUtil::ValidateTextureShaderView(GetDesc(), TextureUsage::ShaderReadWrite);
    }
    return bindlessHandle;
}

BindlessHandle Texture::GetBindlessView(const TextureViewDesc& viewDesc) const
{
    if (!handle.IsValid())
    {
        return {};
    }
    VEX_CHECK(viewDesc.usage == TextureUsage::ShaderRead || viewDesc.usage == TextureUsage::ShaderReadWrite,
              "A bindless handle can only be obtained from a ShaderRead or ShaderReadWrite usage view.");
    return GGraphics->GetRHIView(handle, viewDesc).GetBindlessHandle();
}

const AccelerationStructureDesc& AccelerationStructure::GetDesc() const
{
    return GGraphics->GetRHIAccelerationStructure(handle).GetDesc();
}

BindlessHandle AccelerationStructure::GetBindlessRead() const
{
    if (!handle.IsValid())
    {
        return {};
    }
    return GGraphics->GetRHIView(handle, BufferViewDesc{ .isAccelerationStructure = true }).GetBindlessHandle();
}

} // namespace vex
