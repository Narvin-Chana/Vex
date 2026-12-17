#pragma once

#include <vector>

#include <Vex/RHI/RHIAccelerationStructure.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex::dx12
{
struct DX12GPUContext;

class DX12AccelerationStructure final : public RHIAccelerationStructure
{
public:
    DX12AccelerationStructure(NonNullPtr<DX12GPUContext> ctx, const AccelerationStructureDesc& desc);

    const std::vector<D3D12_RAYTRACING_GEOMETRY_DESC>& GetGeometryDescs() const
    {
        return geometryDescs;
    }

    void InitRayTracingGeometryDesc(const RHIBLASBuildDesc& desc);

    NonNullPtr<DX12GPUContext> ctx;
    std::vector<D3D12_RAYTRACING_GEOMETRY_DESC> geometryDescs;
};

D3D12_RAYTRACING_GEOMETRY_FLAGS ASGeometryFlagsToDX12GeometryFlags(Flags<ASGeometry> flags);
D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS ASBuildFlagsToDX12ASBuildFlags(Flags<ASBuild> flags);
u32 ASInstanceFlagsToDX12InstanceFlags(Flags<ASInstance> flags);

} // namespace vex::dx12

template <>
struct vex::RHIImplType<vex::RHIAccelerationStructure>
{
    using Type = dx12::DX12AccelerationStructure;
};
