#include "VkDescriptorPool.h"

#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkSampler.h>

namespace vex::vk
{

VkDescriptorPool::VkDescriptorPool(NonNullPtr<VkGPUContext> ctx)
    : ctx{ ctx }
{
    std::array poolSize{ ::vk::DescriptorPoolSize{
                             .type = ::vk::DescriptorType::eMutableEXT,
                             .descriptorCount = GDefaultDescriptorPoolSize,
                         },
                         ::vk::DescriptorPoolSize{
                             .type = ::vk::DescriptorType::eSampler,
                             .descriptorCount = GDefaultDescriptorPoolSize,
                         },
                         ::vk::DescriptorPoolSize{
                             .type = ::vk::DescriptorType::eCombinedImageSampler,
                             .descriptorCount = GDefaultDescriptorPoolSize,
                         } };

    ::vk::DescriptorPoolCreateInfo descriptorPoolInfo{
        .flags = ::vk::DescriptorPoolCreateFlagBits::eUpdateAfterBind |
                 ::vk::DescriptorPoolCreateFlagBits::eFreeDescriptorSet,
        .maxSets =
            1024, // External users might need to create more descriptor sets than the bindless one (ImGui for example)
        .poolSizeCount = static_cast<u32>(poolSize.size()),
        .pPoolSizes = poolSize.data(),
    };

    descriptorPool = VEX_VK_CHECK <<= ctx->device->createDescriptorPoolUnique(descriptorPoolInfo);

    bindlessSet.emplace(ctx, *descriptorPool);
}

VkBindlessDescriptorSet& VkDescriptorPool::GetBindlessSet()
{
    return *bindlessSet;
}

} // namespace vex::vk

namespace vex
{

BindlessHandle RHIDescriptorPool::CreateBindlessSampler(const BindlessTextureSampler& textureSampler)
{
    auto& self = Impl();
    // In Vk sampler descriptors can be allocated in the same heap as resource descriptors.
    const BindlessHandle handle = AllocateStaticDescriptor(DescriptorType::Resource);

    ::vk::SamplerCustomBorderColorCreateInfoEXT customBorder;
    const ::vk::SamplerCreateInfo samplerCI =
        vk::GraphicsPipeline::GetVkSamplerCreateInfoFromBindlessTextureSampler(textureSampler, customBorder);
    ::vk::UniqueSampler vkSampler = VEX_VK_CHECK <<= self.ctx->device->createSamplerUnique(samplerCI);

    const ::vk::DescriptorImageInfo imageInfo{ .sampler = *vkSampler };
    self.bindlessSet->UpdateDescriptor(handle, imageInfo, ::vk::DescriptorType::eSampler);

    // Have to keep the sampler alive.
    self.samplers[handle] = std::move(vkSampler);

    return handle;
}

void RHIDescriptorPool::FreeBindlessSampler(BindlessHandle handle)
{
    auto& self = Impl();
    // TODO(https://trello.com/c/T1DY4QOT): Samplers lifespan has to be correctly managed on the GPU timeline.
    self.samplers.erase(handle);
    FreeStaticDescriptor(DescriptorType::Resource, handle);
}

void RHIDescriptorPool::CopyNullDescriptor(DescriptorType, u32 slotIndex)
{
    auto& self = Impl();
    // Vk can ignore descriptorType, since one heap can contain both samplers and resources.
    self.bindlessSet->SetDescriptorToNull(slotIndex);
}

} // namespace vex
