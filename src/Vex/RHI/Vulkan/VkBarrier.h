#pragma once

#include <Vex/Core/Texture.h>

#include <Vex/RHI/RHIBarrier.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkTexture.h>

namespace vex::vk
{

::vk::PipelineStageFlags2 BarrierSyncToVulkan(BarrierSync barrierSync);
::vk::AccessFlags2 BarrierAccessToVulkan(BarrierAccess barrierAccess);
::vk::ImageLayout TextureLayoutToVulkan(TextureLayout textureLayout);

} // namespace vex::vk