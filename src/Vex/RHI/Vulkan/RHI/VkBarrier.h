#pragma once

#include <Vex/RHI/RHIImpl/RHITexture.h>
#include <Vex/Core/Texture.h>

#include <Vex/RHI/RHIBarrier.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

::vk::PipelineStageFlags2 RHIBarrierSyncToVulkan(RHIBarrierSync barrierSync);
::vk::AccessFlags2 RHIBarrierAccessToVulkan(RHIBarrierAccess barrierAccess);
::vk::ImageLayout RHITextureLayoutToVulkan(RHITextureLayout textureLayout);

} // namespace vex::vk