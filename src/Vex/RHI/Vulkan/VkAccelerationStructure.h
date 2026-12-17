#pragma once

#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

#include <Vex/RHI/RHIAccelerationStructure.h>

namespace vex::vk
{
class VkAccelerationStructure final : public RHIAccelerationStructureBase
{
public:
    VkAccelerationStructure(NonNullPtr<VkGPUContext> ctx, const AccelerationStructureDesc& desc);

    virtual const RHIAccelerationStructureBuildInfo& SetupBLASBuild(RHIAllocator& allocator,
                                                                    const RHIBLASBuildDesc& desc) override;
    virtual const RHIAccelerationStructureBuildInfo& SetupTLASBuild(RHIAllocator& allocator,
                                                                    const RHITLASBuildDesc& desc) override;

    virtual std::vector<std::byte> GetInstanceBufferData(const RHITLASBuildDesc& desc) override;
    virtual u32 GetInstanceBufferStride() override;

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