#pragma once

#include <optional>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/RHI/BuildAccelerationStructure.h>
#include <Vex/RHI/RHIImpl/RHIBuffer.h>
#include <Vex/Core/Utility/MaybeUninitialized.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>

namespace vex
{

// RHI version of BLASGeometryDesc
struct RHIBLASGeometryDesc
{
    // For Triangles:
    std::optional<RHIBufferView> vertexBufferView;
    std::optional<RHIIndexBufferView> indexBufferView;
    std::optional<RHIBufferView> transformBufferView;

    // For AABBs:
    // Buffer containing D3D12_RAYTRACING_AABB or VkAabbPositionsKHR
    std::optional<RHIBufferView> aabbBufferView;

    Flags<ASGeometry> flags = ASGeometry::None;
};

// RHI version of BLASBuildDesc
struct RHIBLASBuildDesc
{
    ASGeometryType type = ASGeometryType::Triangles;
    Span<const RHIBLASGeometryDesc> geometries;
};

// RHI version of TLASBuildDesc
struct RHITLASBuildDesc
{
    std::optional<RHIBufferView> instancesView;
    // Description of each individual instance in the TLAS.
    Span<const TLASInstanceDesc> instances;
    // Per-instance BLAS to map each TLAS instance to.
    Span<const NonNullPtr<RHIAccelerationStructure>> perInstanceBLAS;
};

struct RHIAccelerationStructureBuildInfo
{
    // Required size to store the acceleration structure.
    u64 asByteSize;
    // Required size to build the acceleration structure.
    u64 scratchByteSize;
    // Required size to update the acceleration structure.
    u64 updateScratchByteSize;
};

class RHIAccelerationStructureBase
{
public:
    explicit RHIAccelerationStructureBase(const AccelerationStructureDesc& desc)
        : desc(desc)
    {
    }
    RHIAccelerationStructureBase(const RHIAccelerationStructureBase&) = delete;
    RHIAccelerationStructureBase& operator=(const RHIAccelerationStructureBase&) = delete;
    RHIAccelerationStructureBase(RHIAccelerationStructureBase&&) = default;
    RHIAccelerationStructureBase& operator=(RHIAccelerationStructureBase&&) = default;
    ~RHIAccelerationStructureBase();

    const AccelerationStructureDesc& GetDesc() const
    {
        return desc;
    }

    const RHIBuffer& GetRHIBuffer() const
    {
        return *accelerationStructure;
    }

    RHIBuffer& GetRHIBuffer()
    {
        return *accelerationStructure;
    }

    virtual const RHIAccelerationStructureBuildInfo& SetupBLASBuild(RHIAllocator& allocator,
                                                                    const RHIBLASBuildDesc& desc) = 0;
    virtual const RHIAccelerationStructureBuildInfo& SetupTLASBuild(RHIAllocator& allocator,
                                                                    const RHITLASBuildDesc& desc) = 0;

    virtual std::vector<std::byte> GetInstanceBufferData(const RHITLASBuildDesc& desc) = 0;
    virtual u32 GetInstanceBufferStride() = 0;

    void FreeBindlessHandles(RHIDescriptorPool& descriptorPool);
    void FreeAllocation(RHIAllocator& allocator);

protected:
    AccelerationStructureDesc desc;
    MaybeUninitialized<RHIBuffer> accelerationStructure;
    RHIAccelerationStructureBuildInfo prebuildInfo{};
};

} // namespace vex