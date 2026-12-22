#pragma once
#include <variant>

#include <Vex/Core/Resource.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{
struct VkGPUContext;

class VkDescriptorSet final
{
public:
    VkDescriptorSet(NonNullPtr<VkGPUContext> ctx,
                    const ::vk::DescriptorPool& descriptorPool,
                    Span<::vk::DescriptorType> descriptorTypes);

    void UpdateDescriptor(u32 index, ::vk::DescriptorImageInfo createInfo);
    void UpdateDescriptors(u32 startIndex, Span<const ::vk::DescriptorImageInfo> createInfos);
    void UpdateDescriptor(u32 index, ::vk::DescriptorBufferInfo createInfo);
    void UpdateDescriptors(u32 startIndex, Span<const ::vk::DescriptorBufferInfo> createInfos);

    ::vk::UniqueDescriptorSet descriptorSet;
    ::vk::UniqueDescriptorSetLayout descriptorLayout;
    std::vector<::vk::DescriptorType> descriptorTypes;

    NonNullPtr<VkGPUContext> ctx;
};

class VkBindlessDescriptorSet final
{
public:
    VkBindlessDescriptorSet(NonNullPtr<VkGPUContext> ctx, const ::vk::DescriptorPool& descriptorPool, u32 size);
    void UpdateDescriptor(BindlessHandle targetDescriptor, ::vk::DescriptorImageInfo createInfo, bool writeAccess);
    void UpdateDescriptor(BindlessHandle targetDescriptor,
                          ::vk::DescriptorType descType,
                          ::vk::DescriptorBufferInfo createInfo);
    void UpdateDescriptor(BindlessHandle targetDescriptor,
                          ::vk::DescriptorImageInfo createInfo,
                          ::vk::DescriptorType descType);
    void UpdateDescriptor(BindlessHandle targetDescriptor, ::vk::AccelerationStructureKHR accelerationStructure);
    void SetDescriptorToNull(u32 index);

    ::vk::UniqueDescriptorSet descriptorSet;
    ::vk::UniqueDescriptorSetLayout descriptorLayout;
    NonNullPtr<VkGPUContext> ctx;
};

} // namespace vex::vk
