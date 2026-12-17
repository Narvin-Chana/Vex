#include "VkAccelerationStructure.h"

#include <Vex/RHI/PhysicalDevice.h>

#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>

namespace vex::vk
{

namespace VkAccelerationStructure_Internal
{
::vk::TransformMatrixKHR GetVkTransformMatrix(std::array<float, 3 * 4> matrix)
{
    ::vk::TransformMatrixKHR mat;
    std::copy_n(matrix.data(), 12, &mat.matrix[0][0]);
    return mat;
}
} // namespace VkAccelerationStructure_Internal

::vk::GeometryFlagsKHR GeometryFlagsToVkGeometryFlags(Flags<ASGeometry> flags)
{
    ::vk::GeometryFlagsKHR vkFlags{};
    if (flags & ASGeometry::Opaque)
        vkFlags |= ::vk::GeometryFlagBitsKHR::eOpaque;
    if (flags & ASGeometry::NoDuplicateAnyHitInvocation)
        vkFlags |= ::vk::GeometryFlagBitsKHR::eNoDuplicateAnyHitInvocation;
    return vkFlags;
}

::vk::GeometryInstanceFlagsKHR ASInstanceFlagsToVkGeometryInstanceFlags(Flags<ASInstance> flags)
{
    ::vk::GeometryInstanceFlagsKHR vkFlags{};
    if (flags & ASInstance::ForceNonOpaque)
        vkFlags |= ::vk::GeometryInstanceFlagBitsKHR::eForceNoOpaque;
    if (flags & ASInstance::ForceOpaque)
        vkFlags |= ::vk::GeometryInstanceFlagBitsKHR::eForceOpaque;
    if (flags & ASInstance::TriangleCullDisable)
        vkFlags |= ::vk::GeometryInstanceFlagBitsKHR::eTriangleCullDisable;
    if (flags & ASInstance::TriangleFrontCounterClockwise)
        vkFlags |= ::vk::GeometryInstanceFlagBitsKHR::eTriangleFrontCounterclockwise;
    return vkFlags;
}

::vk::BuildAccelerationStructureFlagsKHR ASBuildFlagsToVkASBuildFlags(Flags<ASBuild> flags)
{
    using enum ::vk::BuildAccelerationStructureFlagBitsKHR;
    ::vk::BuildAccelerationStructureFlagsKHR vkFlags{};
    if (flags & ASBuild::AllowCompaction)
        vkFlags |= eAllowCompaction;
    if (flags & ASBuild::AllowUpdate)
        vkFlags |= eAllowUpdate;
    if (flags & ASBuild::MinimizeMemory)
        vkFlags |= eLowMemory;
    if (flags & ASBuild::PreferFastBuild)
        vkFlags |= ePreferFastBuild;
    if (flags & ASBuild::PreferFastTrace)
        vkFlags |= ePreferFastTrace;
    return vkFlags;
}

VkAccelerationStructure::VkAccelerationStructure(NonNullPtr<VkGPUContext> ctx, const AccelerationStructureDesc& desc)
    : RHIAccelerationStructure(desc)
    , ctx{ ctx }
{
}

::vk::DeviceAddress VkAccelerationStructure::GetNativeAddress()
{
    return VEX_VK_CHECK <<= ctx->device.getAccelerationStructureAddressKHR({
               .accelerationStructure = *vkAccelerationStructure,
           });
}

void VkAccelerationStructure::BuildAccelerationStructure(::vk::AccelerationStructureTypeKHR type,
                                                         RHIAllocator& allocator)
{
    ::vk::AccelerationStructureBuildGeometryInfoKHR asBuildInfo{
        .type = type,
        .flags = ASBuildFlagsToVkASBuildFlags(GetDesc().buildFlags),
        .mode = ::vk::BuildAccelerationStructureModeKHR::eBuild,
        .geometryCount = static_cast<u32>(geometries.size()),
        .pGeometries = geometries.data(), // The geometry to build the acceleration structure from
    };

    ::vk::AccelerationStructureBuildSizesInfoKHR asBuildSize =
        ctx->device.getAccelerationStructureBuildSizesKHR(::vk::AccelerationStructureBuildTypeKHR::eDevice,
                                                          asBuildInfo,
                                                          geometryCount);

    prebuildInfo = {
        .asByteSize = asBuildSize.accelerationStructureSize,
        .scratchByteSize = asBuildSize.buildScratchSize,
        .updateScratchByteSize = asBuildSize.updateScratchSize,
    };

    BufferDesc asBufferDesc{
        .name = GetDesc().name,
        .byteSize = prebuildInfo.asByteSize,
        .usage = BufferUsage::AccelerationStructure,
        .memoryLocality = ResourceMemoryLocality::GPUOnly,
    };
    accelerationStructure = std::make_unique<VkBuffer>(ctx, allocator, asBufferDesc);

    ::vk::AccelerationStructureCreateInfoKHR asCreateInfo{
        .buffer = accelerationStructure->Impl().GetNativeBuffer(),
        .size = asBuildSize.accelerationStructureSize,
        .type = type,
    };
    vkAccelerationStructure = VEX_VK_CHECK <<= ctx->device.createAccelerationStructureKHRUnique(asCreateInfo);
}

} // namespace vex::vk

namespace vex
{

const RHIAccelerationStructureBuildInfo& RHIAccelerationStructure::SetupBLASBuild(RHIAllocator& allocator,
                                                                                  const RHIBLASBuildDesc& desc)
{
    auto& self = Impl();
    auto& geometries = self.geometries;
    auto& ranges = self.ranges;
    auto& geometryCount = self.geometryCount;

    geometries.clear();
    ranges.clear();
    geometryCount.clear();

    geometries.reserve(desc.geometries.size());
    ranges.reserve(desc.geometries.size());
    geometryCount.reserve(desc.geometries.size());

    for (const RHIBLASGeometryDesc& geom : desc.geometries)
    {
        ::vk::AccelerationStructureGeometryKHR geometry{};
        if (desc.type == ASGeometryType::Triangles)
        {
            VEX_ASSERT(geom.vertexBufferView);
            VEX_ASSERT(geom.vertexBufferView->view.strideByteSize);

            const u32 vertexCount =
                static_cast<u32>(geom.vertexBufferView->view.GetElementCount(geom.vertexBufferView->buffer->GetDesc()));

            ::vk::IndexType indexType = ::vk::IndexType::eNoneKHR;
            u32 triangleCount = vertexCount / 3;
            if (geom.indexBufferView)
            {
                switch (geom.indexBufferView->view.format)
                {
                case IndexFormat::U16:
                    indexType = ::vk::IndexType::eUint16;
                    break;
                case IndexFormat::U32:
                    indexType = ::vk::IndexType::eUint32;
                    break;
                default:
                    VEX_ASSERT(false, "Unsupported index format");
                }
                const u32 indexCount =
                    geom.indexBufferView->view.region.GetByteSize(geom.indexBufferView->buffer->GetDesc()) /
                    (std::to_underlying(geom.indexBufferView->view.format) / 8);
                triangleCount = indexCount / 3;
            }

            geometryCount.push_back(triangleCount);

            geometry = ::vk::AccelerationStructureGeometryKHR{
                .geometryType = ::vk::GeometryTypeKHR::eTriangles,
                .geometry = {
                    .triangles = {
                        .vertexFormat = ::vk::Format::eR32G32B32Sfloat,
                        .vertexData = { geom.vertexBufferView->buffer->Impl().GetDeviceAddress() + geom.vertexBufferView->view.region.byteOffset },
                        .vertexStride = geom.vertexBufferView->view.strideByteSize,
                        .maxVertex = vertexCount - 1,
                        .indexType = indexType,
                        .indexData = { geom.indexBufferView ? geom.indexBufferView->buffer->Impl().GetDeviceAddress(): ::vk::DeviceAddress{} },
                        .transformData = { geom.transformBufferView ? geom.transformBufferView->buffer->Impl().GetDeviceAddress() : ::vk::DeviceAddress{} },
                    },
                },
            };

            ranges.push_back(::vk::AccelerationStructureBuildRangeInfoKHR{
                .primitiveCount = triangleCount,
                .primitiveOffset =
                    static_cast<u32>(geom.indexBufferView ? geom.indexBufferView->view.region.byteOffset : 0),
                .firstVertex = 0,
                .transformOffset =
                    geom.transformBufferView ? static_cast<u32>(geom.transformBufferView->view.region.byteOffset) : 0,
            });
        }
        else if (desc.type == ASGeometryType::AABBs)
        {
            VEX_ASSERT(geom.aabbBufferView);

            geometry = ::vk::AccelerationStructureGeometryKHR{
                .geometryType = ::vk::GeometryTypeKHR::eAabbs,
                .geometry = {
                    .aabbs = {
                        .data = { geom.aabbBufferView->buffer->Impl().GetDeviceAddress() },
                        .stride = sizeof(VkAabbPositionsKHR),
                    },
                },
            };

            const u32 aabbCount = geom.aabbBufferView->view.GetElementCount(geom.aabbBufferView->buffer->GetDesc());
            geometryCount.push_back(aabbCount);
            ranges.push_back(::vk::AccelerationStructureBuildRangeInfoKHR{
                .primitiveCount = aabbCount,
                .primitiveOffset = static_cast<u32>(geom.aabbBufferView->view.region.byteOffset),
            });
        }

        geometry.flags = vk::GeometryFlagsToVkGeometryFlags(geom.flags);

        geometries.push_back(geometry);
    }

    self.BuildAccelerationStructure(::vk::AccelerationStructureTypeKHR::eBottomLevel, allocator);

    return prebuildInfo;
}

const RHIAccelerationStructureBuildInfo& RHIAccelerationStructure::SetupTLASBuild(RHIAllocator& allocator,
                                                                                  const RHITLASBuildDesc& desc)
{
    auto& self = Impl();
    auto& geometries = self.geometries;
    auto& ranges = self.ranges;
    auto& geometryCount = self.geometryCount;

    geometries.clear();
    ranges.clear();
    geometryCount.clear();

    VEX_ASSERT(desc.instancesView);

    geometries.push_back(::vk::AccelerationStructureGeometryKHR{
        .geometryType = ::vk::GeometryTypeKHR::eInstances,
        .geometry = {
            .instances = {
                .data = { desc.instancesView->buffer->Impl().GetDeviceAddress() }
            },
        },
    });

    auto primitiveCount = static_cast<u32>(desc.instances.size());
    ranges.push_back({
        .primitiveCount = primitiveCount,
        .primitiveOffset = 0,
    });
    geometryCount.push_back(primitiveCount);

    self.BuildAccelerationStructure(::vk::AccelerationStructureTypeKHR::eTopLevel, allocator);

    return prebuildInfo;
}

std::vector<std::byte> RHIAccelerationStructure::GetInstanceBufferData(const RHITLASBuildDesc& desc)
{
    std::vector<::vk::AccelerationStructureInstanceKHR> instances;
    for (const RHITLASInstanceDesc& tlasDesc : desc.instances)
    {
        const TLASInstance& instance = tlasDesc.instance;
        const NonNullPtr<RHIAccelerationStructure> as = tlasDesc.blas;

        instances.push_back(::vk::AccelerationStructureInstanceKHR{
            .transform = vk::VkAccelerationStructure_Internal::GetVkTransformMatrix(instance.transform),
            .instanceCustomIndex = instance.instanceID,
            .mask = instance.instanceMask,
            .instanceShaderBindingTableRecordOffset = instance.instanceContributionToHitGroupIndex,
            .flags = static_cast<VkGeometryInstanceFlagsKHR>(
                vk::ASInstanceFlagsToVkGeometryInstanceFlags(instance.instanceFlags)),
            .accelerationStructureReference = as->Impl().GetNativeAddress(),
        });
    }

    std::span byteSpan{ reinterpret_cast<std::byte*>(instances.data()),
                        instances.size() * sizeof(::vk::AccelerationStructureInstanceKHR) };
    return { byteSpan.begin(), byteSpan.end() };
}

u32 RHIAccelerationStructure::GetInstanceBufferStride()
{
    return sizeof(::vk::AccelerationStructureInstanceKHR);
}

} // namespace vex
