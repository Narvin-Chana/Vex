#pragma once

#include <unordered_map>

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIDescriptorPool.h>

#include <Vex/RHI/Vulkan/VkDescriptorSet.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{
struct VkGPUContext;

class VkDescriptorPool final : public RHIDescriptorPool
{
public:
    VkDescriptorPool(NonNullPtr<VkGPUContext> ctx, u32 size);

    ::vk::DescriptorPool& GetNativeDescriptorPool()
    {
        return *descriptorPool;
    }

    VkBindlessDescriptorSet& GetBindlessSet();

    NonNullPtr<VkGPUContext> ctx;
    ::vk::UniqueDescriptorPool descriptorPool;

    MaybeUninitialized<VkBindlessDescriptorSet> bindlessSet;

    std::unordered_map<BindlessHandle, ::vk::UniqueSampler> samplers;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIDescriptorPool>
{
    using Type = vk::VkDescriptorPool;
};
