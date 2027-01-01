#pragma once

#include <Vex/Core/Utility/MaybeUninitialized.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIResourceLayout.h>

#include <Vex/RHI/Vulkan/VkDescriptorSet.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{
class VkDescriptorPool;
struct VkGPUContext;

class VkResourceLayout final : public RHIResourceLayout
{
public:
    VkResourceLayout(NonNullPtr<VkGPUContext> ctx, NonNullPtr<VkDescriptorPool> descriptorPool);

    ::vk::PipelineLayout GetPipelineLayout() const;
    ::vk::DescriptorSet GetStaticSamplerDescriptorSet() const;

    static ::vk::ShaderStageFlags GetPushConstantStageFlags();

    ::vk::UniquePipelineLayout CreateLayout();
    MaybeUninitialized<VkDescriptorSet> samplerSet;
    std::vector<::vk::UniqueSampler> vkSamplers;

    NonNullPtr<VkGPUContext> ctx;
    NonNullPtr<VkDescriptorPool> descriptorPool;
    ::vk::UniquePipelineLayout pipelineLayout;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIResourceLayout>
{
    using Type = vk::VkResourceLayout;
};
