#pragma once
#include <Vex/Core/Containers/Span.h>

#include <Vex/RHI/RHIFwd.h>

#include <Vex/RHI/Vulkan/VkBuffer.h>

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
    std::unique_ptr<RHIBuffer> shaderTableBuffer;
    u32 entrySize;

    friend class VkRayTracingPipelineState;
};

} // namespace vex::vk
