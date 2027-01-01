#pragma once

#include <optional>

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBuffer.h>

#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{
struct VkGPUContext;

class VkBuffer final : public RHIBuffer
{
public:
    VkBuffer(NonNullPtr<VkGPUContext> ctx, RHIAllocator& allocator, const BufferDesc& desc);

    ::vk::Buffer GetNativeBuffer() const;
    ::vk::DeviceAddress GetDeviceAddress() const;

    NonNullPtr<VkGPUContext> ctx;
    ::vk::UniqueBuffer buffer;
    std::optional<::vk::AccelerationStructureKHR> accelerationStructure;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIBuffer>
{
    using Type = vk::VkBuffer;
};
