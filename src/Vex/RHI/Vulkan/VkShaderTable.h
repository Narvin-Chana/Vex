#pragma once
#include <Vex/Core/Containers/Span.h>
#include <Vex/RHI/Vulkan/VkBuffer.h>

#include <Vex/RHI/RHIFwd.h>

namespace vex::vk
{
struct VkGPUContext;

class VkShaderTable
{
public:
    VkShaderTable(NonNullPtr<VkGPUContext> ctx,
                  RHIAllocator& allocator,
                  std::string_view name,
                  Span<void*> shaderHandles);

    ::vk::StridedDeviceAddressRegionKHR GetDeviceRegion(u32 tableIndex) const;

private:
    MaybeUninitialized<RHIBuffer> shaderTableBuffer;
    u32 entrySize;

    friend class VkRayTracingPipelineState;
};

} // namespace vex::vk
