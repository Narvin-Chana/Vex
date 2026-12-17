#pragma once

#include <Vex/Core/Logger.h>

#include <Vex/RHI/TextureSampler.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkMacros.h>

namespace vex::vk
{

// clang-format off

inline VEX_VK_BEGIN_ENUM_MAPPING(AddressMode, AddressMode, ::vk::SamplerAddressMode, VkSamplerAddressMode)
VEX_VK_ENUM_MAPPING_ENTRY(Wrap, eRepeat)
VEX_VK_ENUM_MAPPING_ENTRY(Border, eClampToBorder)
VEX_VK_ENUM_MAPPING_ENTRY(Mirror, eMirroredRepeat)
VEX_VK_ENUM_MAPPING_ENTRY(Clamp, eClampToEdge)
VEX_VK_ENUM_MAPPING_ENTRY(MirrorOnce, eMirrorClampToEdge)
VEX_VK_END_ENUM_MAPPING

inline VEX_VK_BEGIN_ENUM_MAPPING(FilterMode, FilterMode, ::vk::Filter, VkFilter)
VEX_VK_ENUM_MAPPING_ENTRY(Linear, eLinear)
VEX_VK_ENUM_MAPPING_ENTRY(Point, eNearest)
VEX_VK_ENUM_MAPPING_ENTRY(Anisotropic, eLinear)
VEX_VK_END_ENUM_MAPPING

inline VEX_VK_BEGIN_ENUM_MAPPING(FilterMode, FilterMode, ::vk::SamplerMipmapMode, VkMipMapMode)
VEX_VK_ENUM_MAPPING_ENTRY(Linear, eLinear)
VEX_VK_ENUM_MAPPING_ENTRY(Point, eNearest)
VEX_VK_ENUM_MAPPING_ENTRY(Anisotropic, eLinear)
VEX_VK_END_ENUM_MAPPING

inline VEX_VK_BEGIN_ENUM_MAPPING(BorderColor, BorderColor, ::vk::BorderColor, VkBorderColor)
VEX_VK_ENUM_MAPPING_ENTRY(OpaqueBlackFloat, eFloatOpaqueBlack)
VEX_VK_ENUM_MAPPING_ENTRY(OpaqueBlackInt, eIntOpaqueBlack)
VEX_VK_ENUM_MAPPING_ENTRY(OpaqueWhiteFloat, eFloatOpaqueWhite)
VEX_VK_ENUM_MAPPING_ENTRY(OpaqueWhiteInt, eIntOpaqueWhite)
VEX_VK_ENUM_MAPPING_ENTRY(TransparentBlackFloat, eFloatTransparentBlack)
VEX_VK_ENUM_MAPPING_ENTRY(TransparentBlackInt, eIntTransparentBlack)
VEX_VK_END_ENUM_MAPPING

    // clang-format on

    namespace GraphicsPipeline
{

    ::vk::SamplerCreateInfo GetVkSamplerCreateInfoFromStaticTextureSampler(const StaticTextureSampler& sampler);
    ::vk::SamplerCreateInfo GetVkSamplerCreateInfoFromBindlessTextureSampler(
        const BindlessTextureSampler& sampler,
        ::vk::SamplerCustomBorderColorCreateInfoEXT& customBorder);

} // namespace GraphicsPipeline

} // namespace vex::vk