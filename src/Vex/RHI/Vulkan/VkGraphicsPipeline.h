#pragma once

#include <Vex/Core/GraphicsPipeline.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkMacros.h>

namespace vex
{
struct GraphicsPSOKey;
}

namespace vex::vk::GraphicsPiplineUtils
{

VEX_VK_DECLARE_ENUM_MAPPING(Winding, Winding, ::vk::FrontFace, VkFrontFace);
VEX_VK_DECLARE_ENUM_MAPPING(InputTopology, InputTopology, ::vk::PrimitiveTopology, VkTopology);
VEX_VK_DECLARE_ENUM_MAPPING(PolygonMode, PolygonMode, ::vk::PolygonMode, VkPolygonMode);
VEX_VK_DECLARE_ENUM_MAPPING_FLAGS(CullMode, CullMode, ::vk::CullMode, VkCullMode);

::vk::StencilOpState StencilOpStateToVkStencilOpState(DepthStencilState::StencilOpState op);

} // namespace vex::vk::GraphicsPiplineUtils