#pragma once

#include <Vex/RHI/RHITimestampQueryPool.h>

#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{

class VkTimestampQueryPool final : public RHITimestampQueryPool
{
public:
    ::vk::UniqueQueryPool queryPool;

    NonNullPtr<VkGPUContext> ctx;

public:
    VkTimestampQueryPool(NonNullPtr<VkGPUContext> ctx, RHI& rhi, RHIAllocator& allocator);

    ::vk::QueryPool GetNativeQueryPool() const
    {
        return *queryPool;
    }
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHITimestampQueryPool>
{
    using Type = vk::VkTimestampQueryPool;
};
