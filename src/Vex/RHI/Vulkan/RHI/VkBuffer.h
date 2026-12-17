#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBuffer.h>

#include <Vex/RHI/Vulkan/RHI/VkDescriptorPool.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct BufferDesc;
} // namespace vex

namespace vex::vk
{
struct VkStagingBuffer;
struct VkGPUContext;
struct VkDirectBufferMemory;

class VkBuffer final : public RHIBufferBase
{
public:
    VkBuffer(NonNullPtr<VkGPUContext> ctx, VkAllocator& allocator, const BufferDesc& desc);

    void AllocateBindlessHandle(RHIDescriptorPool& descriptorPool,
                                BindlessHandle handle,
                                const BufferViewDesc& viewDesc) override;
    ::vk::Buffer GetNativeBuffer();
    ::vk::DeviceAddress GetDeviceAddress() const;

private:
    NonNullPtr<VkGPUContext> ctx;

    ::vk::UniqueBuffer buffer;

#if !VEX_USE_CUSTOM_RESOURCE_ALLOCATOR
    ::vk::UniqueDeviceMemory memory;
#endif

    friend struct VkStagedBufferMemory;
    friend struct VkDirectBufferMemory;
};

} // namespace vex::vk
