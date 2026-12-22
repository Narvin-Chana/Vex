#pragma once

#include <variant>

#include <Vex/Core/Utility/Hash.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHITexture.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct RHITextureBinding;
}
namespace vex::vk
{

namespace VkTextureUtil
{
::vk::ImageAspectFlags GetDepthAspectFlags(TextureFormat format);
::vk::ImageAspectFlags BindingAspectToVkAspectFlags(TextureAspect aspect);
::vk::ImageAspectFlags GetFormatAspectFlags(TextureFormat format);
::vk::ImageAspectFlags AspectFlagFromPlaneIndex(TextureFormat format, u32 plane);
} // namespace VkTextureUtil

} // namespace vex::vk

namespace vex::vk
{
struct VkGPUContext;
class VkDescriptorPool;

class VkTexture final : public RHITexture
{
public:
    // BackBuffer constructor:
    VkTexture(NonNullPtr<VkGPUContext> ctx, TextureDesc&& desc, ::vk::Image backbufferImage);

    // UniqueImage constructors:
    // Takes ownership of the image
    VkTexture(NonNullPtr<VkGPUContext> ctx, const TextureDesc& desc, ::vk::UniqueImage rawImage);
    VkTexture(NonNullPtr<VkGPUContext> ctx, TextureDesc&& desc, ::vk::UniqueImage rawImage);

    // Creates a new image from the description
    VkTexture(NonNullPtr<VkGPUContext> ctx, RHIAllocator& allocator, TextureDesc&& desc);

    [[nodiscard]] ::vk::Image GetNativeTexture() const;

    [[nodiscard]] bool IsBackBufferTexture() const
    {
        return isBackBuffer;
    }

    ::vk::ImageView GetOrCreateImageView(const TextureViewDesc& view);

    struct CacheEntry
    {
        BindlessHandle handle = GInvalidBindlessHandle;
        ::vk::UniqueImageView view;
    };
    // TODO: could potentially combine these?
    std::unordered_map<TextureViewDesc, CacheEntry> bindlessCache;
    std::unordered_map<TextureViewDesc, ::vk::UniqueImageView> viewCache;

    void CreateImage(RHIAllocator& allocator);

    NonNullPtr<VkGPUContext> ctx;

    bool isBackBuffer;
#if !VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    // Only valid if type == UniqueImage.
    // Order is important, destroy the memory AFTER the image!
    ::vk::UniqueDeviceMemory memory;
#endif
    std::variant<::vk::Image, ::vk::UniqueImage> image;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHITexture>
{
    using Type = vk::VkTexture;
};
