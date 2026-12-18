#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>
#include <Vex/Core/ViewDesc.h>

#include <Vex/RHI/RHIBufferView.h>

namespace vex::vk
{

struct VkGPUContext;
class VkBuffer;

class VkBufferView final : public RHIBufferView
{
public:
    VkBufferView(NonNullPtr<VkGPUContext> ctx, VkBuffer& buffer, const BufferViewDesc& desc);
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIBufferView>
{
    using Type = vk::VkBufferView;
};
