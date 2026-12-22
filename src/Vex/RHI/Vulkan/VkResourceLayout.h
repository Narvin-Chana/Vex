#pragma once

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Utility/MaybeUninitialized.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIResourceLayout.h>

#include <Vex/RHI/Vulkan/VkDescriptorSet.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct StaticTextureSampler;
} // namespace vex

namespace vex::vk
{
class VkDescriptorPool;
struct VkGPUContext;

class VkResourceLayout final : public RHIResourceLayout
{
public:
    VkResourceLayout(NonNullPtr<VkGPUContext> ctx,
                     NonNullPtr<VkDescriptorPool> descriptorPool,
                     Span<const StaticTextureSampler> staticSamplers);

    ::vk::PipelineLayout GetPipelineLayout() const;
    ::vk::DescriptorSet GetStaticSamplerDescriptorSet() const;

    static ::vk::ShaderStageFlags GetPushConstantStageFlags();

    ::vk::UniquePipelineLayout CreateLayout(Span<const StaticTextureSampler> staticSamplers);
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
