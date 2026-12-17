#pragma once

#include <array>
#include <optional>
#include <vector>

#include <Vex/Core/AccelerationStructure.h>
#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/EnumFlags.h>
#include <Vex/Framework/Bindings.h>
#include <Vex/Framework/ResourceHandles.h>

namespace vex
{

struct BLASGeometryDesc
{
    // For Triangles:
    // Geometry vertices.
    BufferBinding vertexBufferBinding;
    // Optional index buffer for the geometry.
    std::optional<IndexBufferBinding> indexBufferBinding;
    // Optional 3x4 transform matrix to apply to vertices before building the BLAS.
    std::optional<std::array<float, 3 * 4>> transform;

    // For AABBs:
    // Buffer containing D3D12_RAYTRACING_AABB or VkAabbPositionsKHR
    std::vector<AABB> aabbs;

    Flags<ASGeometry> flags = ASGeometry::Opaque;
};

struct BLASBuildDesc
{
    ASGeometryType type = ASGeometryType::Triangles;

    // Geometry to include in this BLAS.
    // Typically, you'd have only one geometry per BLAS (one mesh or a mesh and its connected parts, eg: a car with its
    // wheels).
    Span<const BLASGeometryDesc> geometry;

    // TODO(https://trello.com/c/LIEtASpP): handle BLAS update.
};

struct TLASInstanceDesc
{
    // 3x4 row-major transform matrix.
    std::array<float, 3 * 4> transform{
        // clang-format off
        1, 0, 0, 0, 
        0, 1, 0, 0,
        0, 0, 1, 0,
        // clang-format on
    };

    // Custom InstanceID for user usage in RT shaders.
    u32 instanceID : 24 = 0;
    // Custom InstanceMask for user usage in RT shaders.
    u32 instanceMask : 8 = 0xFF;
    // Shader Binding Table (SBT) offset.
    u32 instanceContributionToHitGroupIndex = 0;
    // Flags for the instance.
    Flags<ASInstance> instanceFlags = ASInstance::ForceOpaque;

    // Handle to this instance's corresponding BLAS.
    AccelerationStructure blas;
};

struct TLASBuildDesc
{
    // TLAS instances.
    Span<const TLASInstanceDesc> instances;
};

} // namespace vex