#pragma once

#include <Vex/Core/Texture.h>

#include <Vex/RHI/RHIBarrier.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkTexture.h>

namespace vex::vk
{

::vk::PipelineStageFlags2 BarrierSyncToVulkan(Flags<BarrierSync> barrierSync);
::vk::AccessFlags2 BarrierAccessToVulkan(Flags<BarrierAccess> barrierAccess);
::vk::ImageLayout TextureLayoutToVulkan(TextureLayout textureLayout);

} // namespace vex::vk