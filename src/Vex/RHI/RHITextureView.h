#pragma once

#include <optional>

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIDescriptorPool.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

class RHITextureView : public RHIObject
{
public:
    RHITextureView(const RHITextureView&) = delete;
    RHITextureView& operator=(const RHITextureView&) = delete;
    RHITextureView(RHITextureView&&) = delete;
    RHITextureView& operator=(RHITextureView&&) = delete;

    [[nodiscard]] RHITexture& GetTexture() const
    {
        return *texture;
    }

    [[nodiscard]] const TextureViewDesc& GetDesc() const
    {
        return desc;
    }

    // Invalid for render target and depth stencil views.
    [[nodiscard]] BindlessHandle GetBindlessHandle() const
    {
        return bindlessDescriptor ? bindlessDescriptor->GetHandle() : GInvalidBindlessHandle;
    }

protected:
    RHITextureView(RHITexture& texture, const TextureViewDesc& desc)
        : texture(texture)
        , desc(desc)
    {
    }

    NonNullPtr<RHITexture> texture;
    TextureViewDesc desc;
    std::optional<RHIBindlessDescriptor> bindlessDescriptor;
};

} // namespace vex
