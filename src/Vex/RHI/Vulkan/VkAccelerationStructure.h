#pragma once

#include <Vex/RHI/RHIAccelerationStructure.h>

#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex::vk
{
class VkAccelerationStructure final : public RHIAccelerationStructure
{
public:
    VkAccelerationStructure(NonNullPtr<VkGPUContext> ctx, const AccelerationStructureDesc& desc);

    std::vector<u32> geometryCount;
    std::vector<::vk::AccelerationStructureGeometryKHR> geometries;
    std::vector<::vk::AccelerationStructureBuildRangeInfoKHR> ranges;
    NonNullPtr<VkGPUContext> ctx;

    ::vk::UniqueAccelerationStructureKHR vkAccelerationStructure;

    ::vk::DeviceAddress GetNativeAddress();

    void BuildAccelerationStructure(::vk::AccelerationStructureTypeKHR type, RHIAllocator& allocator);
};

::vk::GeometryInstanceFlagsKHR ASInstanceFlagsToVkGeometryInstanceFlags(Flags<ASInstance> flags);
::vk::GeometryFlagsKHR GeometryFlagsToVkGeometryFlags(Flags<ASGeometry> flags);
::vk::BuildAccelerationStructureFlagsKHR ASBuildFlagsToVkASBuildFlags(Flags<ASBuild> flags);
} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHIAccelerationStructure>
{
    using Type = vk::VkAccelerationStructure;
};
