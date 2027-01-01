#include "VkResourceLayout.h"

#include <Vex/Core/TextureSampler.h>
#include <VexMacros.h>

#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkDescriptorPool.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>
#include <Vex/RHI/Vulkan/VkSampler.h>

namespace vex::vk
{

VkResourceLayout::VkResourceLayout(NonNullPtr<VkGPUContext> ctx,
                                   NonNullPtr<VkDescriptorPool> descriptorPool,
                                   Span<const StaticTextureSampler> staticSamplers)
    : ctx{ ctx }
    , descriptorPool{ descriptorPool }
{
    std::array<::vk::DescriptorType, GMaxStaticSamplerCount> descriptorTypes{};
    std::fill_n(descriptorTypes.begin(), staticSamplers.size(), ::vk::DescriptorType::eSampler);
    samplerSet = VkDescriptorSet(ctx, *descriptorPool->descriptorPool, descriptorTypes);

    pipelineLayout = CreateLayout(staticSamplers);
}

::vk::PipelineLayout VkResourceLayout::GetPipelineLayout() const
{
    return *pipelineLayout;
}

::vk::DescriptorSet VkResourceLayout::GetStaticSamplerDescriptorSet() const
{
    return *samplerSet->descriptorSet;
}

::vk::ShaderStageFlags VkResourceLayout::GetPushConstantStageFlags()
{
    return ::vk::ShaderStageFlagBits::eAll;
}

::vk::UniquePipelineLayout VkResourceLayout::CreateLayout(Span<const StaticTextureSampler> staticSamplers)
{
    ::vk::PushConstantRange range{ .stageFlags = GetPushConstantStageFlags(),
                                   .offset = 0,
                                   .size = ctx->physicalDevice->GetMaxLocalConstantsByteSize() };

    std::array layouts = { *descriptorPool->GetBindlessSet().descriptorLayout, *samplerSet->descriptorLayout };
    ::vk::PipelineLayoutCreateInfo createInfo{ .setLayoutCount = static_cast<u32>(layouts.size()),
                                               .pSetLayouts = layouts.data(),
                                               .pushConstantRangeCount = 1,
                                               .pPushConstantRanges = &range };

    ::vk::UniquePipelineLayout vkPipelineLayout = VEX_VK_CHECK <<= ctx->device->createPipelineLayoutUnique(createInfo);

    std::vector<::vk::WriteDescriptorSet> writeSets;
    // Needed because writeSets stores a pointer to descriptorImageInfos
    std::vector<::vk::DescriptorImageInfo> descriptorImageInfos;
    writeSets.reserve(staticSamplers.size());
    descriptorImageInfos.reserve(staticSamplers.size());

    for (u32 i = 0; i < staticSamplers.size(); ++i)
    {
        const StaticTextureSampler& sampler = staticSamplers[i];
        ::vk::SamplerCreateInfo samplerCI = GraphicsPipeline::GetVkSamplerCreateInfoFromStaticTextureSampler(sampler);
        ::vk::UniqueSampler vkSampler = VEX_VK_CHECK <<= ctx->device->createSamplerUnique(samplerCI);

        descriptorImageInfos.emplace_back(*vkSampler);

        vkSamplers.push_back(std::move(vkSampler));
    }

    samplerSet->UpdateDescriptors(0, descriptorImageInfos);

    return vkPipelineLayout;
}

} // namespace vex::vk
