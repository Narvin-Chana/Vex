#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHITextureView.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkGPUContext;
class VkTexture;

class VkTextureView final : public RHITextureView
{
public:
    VkTextureView(NonNullPtr<VkGPUContext> ctx, VkTexture& texture, const TextureViewDesc& desc);

    [[nodiscard]] ::vk::ImageView GetNativeImageView() const
    {
        return *imageView;
    }

private:
    ::vk::UniqueImageView imageView;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHITextureView>
{
    using Type = vk::VkTextureView;
};
