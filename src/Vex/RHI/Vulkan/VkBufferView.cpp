#include "VkBufferView.h"

#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkDescriptorPool.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>

namespace vex::vk
{

VkBufferView::VkBufferView(NonNullPtr<VkGPUContext> ctx, VkBuffer& buffer, const BufferViewDesc& desc)
    : RHIBufferView(*ctx->descriptorPool)
{
    ctx->descriptorPool->Impl().GetBindlessSet().UpdateDescriptor(
        GetBindlessHandle(),
        desc.usage == BufferBindingUsage::UniformBuffer ? ::vk::DescriptorType::eUniformBuffer
                                                        : ::vk::DescriptorType::eStorageBuffer,
        ::vk::DescriptorBufferInfo{
            .buffer = buffer.GetNativeBuffer(),
            .offset = desc.region.byteOffset,
            .range = desc.region.GetByteSize(buffer.GetDesc()),
        });
}

} // namespace vex::vk
