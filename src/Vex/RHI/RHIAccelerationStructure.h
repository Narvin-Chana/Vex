#pragma once

#include <memory>
#include <optional>
#include <vector>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIBindings.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

// RHI version of BLASGeometryDesc
struct RHIBLASGeometryDesc
{
    // For Triangles:
    std::optional<RHIBufferRange> vertexBuffer;
    std::optional<RHIBufferRange> indexBuffer;
    IndexFormat indexFormat = IndexFormat::U32;
    std::optional<RHIBufferRange> transformBuffer;

    // For AABBs:
    // Buffer containing D3D12_RAYTRACING_AABB or VkAabbPositionsKHR
    std::optional<RHIBufferRange> aabbBuffer;

    Flags<ASGeometry> flags = ASGeometry::None;
};

// RHI version of BLASBuildDesc
struct RHIBLASBuildDesc
{
    ASGeometryType type = ASGeometryType::Triangles;
    Span<const RHIBLASGeometryDesc> geometries;
};

struct RHITLASInstanceDesc
{
    TLASInstance instance;
    NonNullPtr<RHIAccelerationStructure> blas;
};

// RHI version of TLASBuildDesc
struct RHITLASBuildDesc
{
    std::optional<RHIBufferRange> instanceBuffer;
    Span<const RHITLASInstanceDesc> instances;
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

class RHIAccelerationStructure : public RHIObject
{
public:
    ~RHIAccelerationStructure() override;
    RHIAccelerationStructure(const RHIAccelerationStructure&) = delete;
    RHIAccelerationStructure& operator=(const RHIAccelerationStructure&) = delete;
    RHIAccelerationStructure(RHIAccelerationStructure&&) = delete;
    RHIAccelerationStructure& operator=(RHIAccelerationStructure&&) = delete;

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

    // Setup can only be called once, a rebuild needs a new acceleration structure.
    [[nodiscard]] bool IsSetup() const
    {
        return accelerationStructure != nullptr;
    }

#pragma region API-Specific
    const RHIAccelerationStructureBuildInfo& SetupBLASBuild(const RHIBLASBuildDesc& blasBuildDesc);
    const RHIAccelerationStructureBuildInfo& SetupTLASBuild(const RHITLASBuildDesc& tlasBuildDesc);

    std::vector<std::byte> GetInstanceBufferData(const RHITLASBuildDesc& tlasBuildDesc);
#pragma endregion

protected:
    explicit RHIAccelerationStructure(const AccelerationStructureDesc& desc);

    AccelerationStructureDesc desc;
    std::unique_ptr<RHIBuffer> accelerationStructure;
    RHIAccelerationStructureBuildInfo prebuildInfo{};
};

} // namespace vex