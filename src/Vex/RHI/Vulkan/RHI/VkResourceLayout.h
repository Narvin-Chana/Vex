#pragma once

#include <Vex/Core/Utility/MaybeUninitialized.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIResourceLayout.h>

#include <Vex/RHI/Vulkan/RHI/VkDescriptorSet.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{
class VkDescriptorPool;
struct VkGPUContext;

class VkResourceLayout final : public RHIResourceLayoutBase
{
public:
    VkResourceLayout(NonNullPtr<VkGPUContext> ctx, NonNullPtr<VkDescriptorPool> descriptorPool);

    ::vk::PipelineLayout GetPipelineLayout() const;
    ::vk::DescriptorSet GetStaticSamplerDescriptorSet() const;

    static ::vk::ShaderStageFlags GetPushConstantStageFlags();

private:
    virtual void Cleanup(std::vector<RHIDeferredRelease>& deferredReleases) override;
    virtual void Compile() override;

    ::vk::UniquePipelineLayout CreateLayout();
    MaybeUninitialized<VkDescriptorSet> samplerSet;
    std::vector<::vk::UniqueSampler> vkSamplers;

    NonNullPtr<VkGPUContext> ctx;
    NonNullPtr<VkDescriptorPool> descriptorPool;
    ::vk::UniquePipelineLayout pipelineLayout;
};

} // namespace vex::vk