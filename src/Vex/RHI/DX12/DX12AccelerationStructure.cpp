#include "DX12AccelerationStructure.h"

#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/DX12/DX12Buffer.h>
#include <Vex/RHI/DX12/DX12GPUContext.h>

namespace vex::dx12
{

DX12AccelerationStructure::DX12AccelerationStructure(NonNullPtr<DX12GPUContext> ctx, const AccelerationStructureDesc& desc)
    : RHIAccelerationStructure(desc)
    , ctx(ctx)
{
}

void DX12AccelerationStructure::InitRayTracingGeometryDesc(const RHIBLASBuildDesc& desc)
{
    // Fill in the BLAS geometry descs.
    geometryDescs.clear();
    geometryDescs.reserve(desc.geometries.size());
    for (const RHIBLASGeometryDesc& rhiGeometryDesc : desc.geometries)
    {
        D3D12_RAYTRACING_GEOMETRY_DESC geometryDesc{};
        geometryDesc.Flags = ASGeometryFlagsToDX12GeometryFlags(rhiGeometryDesc.flags);

        if (desc.type == ASGeometryType::Triangles)
        {
            geometryDesc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_TRIANGLES;

            const D3D12_VERTEX_BUFFER_VIEW vbView =
                rhiGeometryDesc.vertexBufferView->buffer->Impl().GetVertexBufferView(
                    rhiGeometryDesc.vertexBufferView->view);
            geometryDesc.Triangles.VertexBuffer = {
                .StartAddress = vbView.BufferLocation,
                .StrideInBytes = vbView.StrideInBytes,
            };
            geometryDesc.Triangles.VertexCount = vbView.SizeInBytes / vbView.StrideInBytes;
            geometryDesc.Triangles.VertexFormat = DXGI_FORMAT_R32G32B32_FLOAT;

            if (rhiGeometryDesc.indexBufferView.has_value())
            {
                const D3D12_INDEX_BUFFER_VIEW ibView =
                    rhiGeometryDesc.indexBufferView->buffer->Impl().GetIndexBufferView(
                        rhiGeometryDesc.indexBufferView->view);
                geometryDesc.Triangles.IndexBuffer = ibView.BufferLocation;
                geometryDesc.Triangles.IndexCount =
                    ibView.SizeInBytes / (std::to_underlying(rhiGeometryDesc.indexBufferView->view.format) / 8);
                geometryDesc.Triangles.IndexFormat = ibView.Format;
            }
            else
            {
                geometryDesc.Triangles.IndexFormat = DXGI_FORMAT_UNKNOWN;
            }

            if (rhiGeometryDesc.transformBufferView.has_value())
            {
                geometryDesc.Triangles.Transform3x4 =
                    rhiGeometryDesc.transformBufferView->buffer->Impl().GetGPUVirtualAddress() +
                    rhiGeometryDesc.transformBufferView->view.region.byteOffset;
            }
        }
        else if (desc.type == ASGeometryType::AABBs)
        {
            const RHIBufferView& aabbView = *rhiGeometryDesc.aabbBufferView;
            const BufferDesc& aabbDesc = aabbView.buffer->GetDesc();
            const u32 aabbCount = aabbView.view.GetElementCount(aabbDesc);
            VEX_ASSERT(aabbCount > 0, "AABB geometry must have atleast one AABB.");
            VEX_ASSERT(aabbView.view.strideByteSize == sizeof(D3D12_RAYTRACING_AABB),
                       "AABB stride must be 24 bytes (6 floats: MinX, MinY, MinZ, MaxX, MaxY, MaxZ)");
            D3D12_GPU_VIRTUAL_ADDRESS virtualAddress =
                aabbView.buffer->Impl().GetGPUVirtualAddress() + aabbView.view.region.byteOffset;
            VEX_ASSERT(ByteUtil::IsAligned<u64>(virtualAddress, D3D12_RAYTRACING_AABB_BYTE_ALIGNMENT),
                       "Virtual address for aabb buffer must be aligned to D3D12_RAYTRACING_AABB_BYTE_ALIGNMENT.");
            geometryDesc.Type = D3D12_RAYTRACING_GEOMETRY_TYPE_PROCEDURAL_PRIMITIVE_AABBS;
            geometryDesc.AABBs = {
                .AABBCount = aabbCount,
                .AABBs = {
                    .StartAddress = virtualAddress,
                    .StrideInBytes = sizeof(D3D12_RAYTRACING_AABB),
                },
            };
        }
        else
        {
            VEX_ASSERT(false, "Unsupported BLAS geometry type.");
        }

        geometryDescs.push_back(std::move(geometryDesc));
    }
}

D3D12_RAYTRACING_GEOMETRY_FLAGS ASGeometryFlagsToDX12GeometryFlags(Flags<ASGeometry> flags)
{
    return static_cast<D3D12_RAYTRACING_GEOMETRY_FLAGS>(flags.data);
}

D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS ASBuildFlagsToDX12ASBuildFlags(Flags<ASBuild> flags)
{
    return static_cast<D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAGS>(flags.data);
}

u32 ASInstanceFlagsToDX12InstanceFlags(Flags<ASInstance> flags)
{
    u32 dxFlags = D3D12_RAYTRACING_INSTANCE_FLAG_NONE;
    if (flags & ASInstance::TriangleCullDisable)
    {
        dxFlags |= D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_CULL_DISABLE;
    }
    if (flags & ASInstance::TriangleFrontCounterClockwise)
    {
        dxFlags |= D3D12_RAYTRACING_INSTANCE_FLAG_TRIANGLE_FRONT_COUNTERCLOCKWISE;
    }
    if (flags & ASInstance::ForceOpaque)
    {
        dxFlags |= D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_OPAQUE;
    }
    if (flags & ASInstance::ForceNonOpaque)
    {
        dxFlags |= D3D12_RAYTRACING_INSTANCE_FLAG_FORCE_NON_OPAQUE;
    }
    return dxFlags;
}

} // namespace vex::dx12

namespace vex
{

const RHIAccelerationStructureBuildInfo& RHIAccelerationStructure::SetupBLASBuild(RHIAllocator& allocator,
                                                                                  const RHIBLASBuildDesc& tlasBuildDesc)
{
    auto& self = Impl();
    VEX_ASSERT(!accelerationStructure, "Cannot call setup when the acceleration structure is already setup!");
    self.InitRayTracingGeometryDesc(tlasBuildDesc);

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS buildInputs{
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL,
        .Flags = dx12::ASBuildFlagsToDX12ASBuildFlags(GetDesc().buildFlags),
        .NumDescs = static_cast<u32>(self.geometryDescs.size()),
        .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY,
        .pGeometryDescs = self.geometryDescs.data(),
        // TODO(https://trello.com/c/YPn5ypzR): handle opacity micromaps
    };
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO dx12PrebuildInfo{};
    self.ctx->device->GetRaytracingAccelerationStructurePrebuildInfo(&buildInputs, &dx12PrebuildInfo);

    prebuildInfo = {
        .asByteSize = dx12PrebuildInfo.ResultDataMaxSizeInBytes,
        .scratchByteSize = dx12PrebuildInfo.ScratchDataSizeInBytes,
        .updateScratchByteSize = dx12PrebuildInfo.UpdateScratchDataSizeInBytes,
    };

    // Create the actual AS buffer.
    BufferDesc asDesc{
        .name = GetDesc().name,
        .byteSize = prebuildInfo.asByteSize,
        .usage = BufferUsage::AccelerationStructure,
        .memoryLocality = ResourceMemoryLocality::GPUOnly,
    };
    accelerationStructure = std::make_unique<dx12::DX12Buffer>(self.ctx, allocator, asDesc);

    return prebuildInfo;
}

const RHIAccelerationStructureBuildInfo& RHIAccelerationStructure::SetupTLASBuild(RHIAllocator& allocator,
                                                                                  const RHITLASBuildDesc& tlasBuildDesc)
{
    auto& self = Impl();
    VEX_ASSERT(!accelerationStructure, "Cannot call setup when the acceleration structure is already setup!");

    D3D12_BUILD_RAYTRACING_ACCELERATION_STRUCTURE_INPUTS buildInputs{
        .Type = D3D12_RAYTRACING_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL,
        .Flags = dx12::ASBuildFlagsToDX12ASBuildFlags(GetDesc().buildFlags),
        .NumDescs = static_cast<u32>(tlasBuildDesc.instances.size()),
        .DescsLayout = D3D12_ELEMENTS_LAYOUT_ARRAY,
    };
    D3D12_RAYTRACING_ACCELERATION_STRUCTURE_PREBUILD_INFO dx12PrebuildInfo{};
    self.ctx->device->GetRaytracingAccelerationStructurePrebuildInfo(&buildInputs, &dx12PrebuildInfo);

    prebuildInfo = {
        .asByteSize = dx12PrebuildInfo.ResultDataMaxSizeInBytes,
        .scratchByteSize = dx12PrebuildInfo.ScratchDataSizeInBytes,
        .updateScratchByteSize = dx12PrebuildInfo.UpdateScratchDataSizeInBytes,
    };

    // Create the actual AS buffer.
    BufferDesc asDesc{
        .name = GetDesc().name,
        .byteSize = prebuildInfo.asByteSize,
        .usage = BufferUsage::AccelerationStructure,
        .memoryLocality = ResourceMemoryLocality::GPUOnly,
    };
    accelerationStructure = std::make_unique<dx12::DX12Buffer>(self.ctx, allocator, asDesc);

    return prebuildInfo;
}

std::vector<std::byte> RHIAccelerationStructure::GetInstanceBufferData(const RHITLASBuildDesc& tlasBuildDesc)
{
    std::vector<D3D12_RAYTRACING_INSTANCE_DESC> instanceDescs;
    for (const RHITLASInstanceDesc& tlasInstanceDesc : tlasBuildDesc.instances)
    {
        const TLASInstance& instance = tlasInstanceDesc.instance;
        D3D12_RAYTRACING_INSTANCE_DESC instanceDesc{
            .InstanceID = instance.instanceID,
            .InstanceMask = instance.instanceMask,
            .InstanceContributionToHitGroupIndex = instance.instanceContributionToHitGroupIndex,
            .Flags = dx12::ASInstanceFlagsToDX12InstanceFlags(instance.instanceFlags),
            .AccelerationStructure = tlasInstanceDesc.blas->GetRHIBuffer().Impl().GetGPUVirtualAddress(),
        };
        std::memcpy(instanceDesc.Transform, instance.transform.data(), instance.transform.size() * sizeof(float));

        instanceDescs.push_back(instanceDesc);
    }

    std::span byteSpan{ reinterpret_cast<std::byte*>(instanceDescs.data()),
                        instanceDescs.size() * sizeof(D3D12_RAYTRACING_INSTANCE_DESC) };
    return { byteSpan.begin(), byteSpan.end() };
}

u32 RHIAccelerationStructure::GetInstanceBufferStride()
{
    return sizeof(D3D12_RAYTRACING_INSTANCE_DESC);
}

} // namespace vex
