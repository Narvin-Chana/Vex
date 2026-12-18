#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIView.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

struct VkGPUContext;
class VkTexture;
class VkBuffer;

class VkView final : public RHIView
{
public:
    VkView(NonNullPtr<VkGPUContext> ctx, VkTexture& texture, const TextureViewDesc& desc);
    VkView(NonNullPtr<VkGPUContext> ctx, VkBuffer& buffer, const BufferViewDesc& desc);

    // Only valid for texture views.
    [[nodiscard]] ::vk::ImageView GetNativeImageView() const
    {
        return *imageView;
    }

private:
    ::vk::UniqueImageView imageView;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIView>
{
    using Type = vk::VkView;
};
