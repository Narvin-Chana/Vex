#include "VkPipelineState.h"

#include <algorithm>

#include <Vex/Core/RayTracing.h>
#include <Vex/Core/Utility/ByteUtils.h>

#include <Vex/RHI/Vulkan/VkAccelerationStructure.h>
#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkDebug.h>
#include <Vex/RHI/Vulkan/VkDeferredRelease.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkFormats.h>
#include <Vex/RHI/Vulkan/VkGraphicsPipeline.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>
#include <Vex/RHI/Vulkan/VkResourceLayout.h>

namespace vex::vk
{

VkGraphicsPipelineState::VkGraphicsPipelineState(std::string name,
                                                 const Key& key,
                                                 NonNullPtr<VkGPUContext> ctx,
                                                 ::vk::PipelineCache psoCache)
    : RHIGraphicsPipelineState(std::move(name), key)
    , ctx{ ctx }
    , psoCache{ psoCache }
{
}

void VkGraphicsPipelineState::CreateGraphicsPipeline(RHIResourceLayout& resourceLayout,
                                                     std::span<const ::vk::PipelineShaderStageCreateInfo> stages,
                                                     std::span<const ::vk::DynamicState> dynamicStates)
{
    ::vk::PipelineVertexInputStateCreateInfo pipelineVertexInputStateCI{};

    ::vk::PipelineInputAssemblyStateCreateInfo inputAssemblyState{
        .topology = GraphicsPiplineUtils::InputTopologyToVkTopology(key.inputAssembly.topology),
        .primitiveRestartEnable = key.inputAssembly.primitiveRestartEnabled,
    };

    ::vk::PipelineRasterizationStateCreateInfo rasterCI{
        .depthClampEnable = key.rasterizerState.depthClampEnabled,
        .polygonMode = GraphicsPiplineUtils::PolygonModeToVkPolygonMode(key.rasterizerState.polygonMode),
        .cullMode = GraphicsPiplineUtils::CullModeToVkCullMode(key.rasterizerState.cullMode),
        .frontFace = GraphicsPiplineUtils::WindingToVkFrontFace(key.rasterizerState.winding),
        .depthBiasEnable = key.rasterizerState.depthBiasEnabled,
        .depthBiasConstantFactor = key.rasterizerState.depthBiasConstantFactor,
        .depthBiasClamp = key.rasterizerState.depthBiasClamp,
        .depthBiasSlopeFactor = key.rasterizerState.depthBiasSlopeFactor,
        // Wide lines are not supported in DX12, so we always use the default width.
        .lineWidth = 1.0f,
    };

    ::vk::PipelineMultisampleStateCreateInfo multisamplingStateCI{
        .rasterizationSamples = ::vk::SampleCountFlagBits::e1,
        .sampleShadingEnable = false,
        .minSampleShading = 1.0f,
        .pSampleMask = nullptr,
        .alphaToCoverageEnable = false,
        .alphaToOneEnable = false,
    };

    ::vk::PipelineDepthStencilStateCreateInfo depthStateCI{
        .depthTestEnable = key.depthStencilState.depthTestEnabled,
        .depthWriteEnable = key.depthStencilState.depthWriteEnabled,
        .depthCompareOp = static_cast<::vk::CompareOp>(key.depthStencilState.depthCompareOp),
        .depthBoundsTestEnable = key.depthStencilState.depthBoundsTestEnabled,
        .stencilTestEnable = key.depthStencilState.stencilTestEnabled,
        .front = GraphicsPiplineUtils::StencilOpStateToVkStencilOpState(key.depthStencilState.front),
        .back = GraphicsPiplineUtils::StencilOpStateToVkStencilOpState(key.depthStencilState.back),
        // Depth bounds are dynamic state (see RHICommandList::SetDepthBounds).
    };

    std::vector<::vk::PipelineColorBlendAttachmentState> colorAttachments(key.colorBlendState.attachments.size());
    std::ranges::transform(
        key.colorBlendState.attachments,
        colorAttachments.begin(),
        [](const ColorBlendState::ColorBlendAttachment& attachment)
        {
            return ::vk::PipelineColorBlendAttachmentState{
                .blendEnable = attachment.blendEnabled,
                .srcColorBlendFactor = static_cast<::vk::BlendFactor>(attachment.srcColorBlendFactor),
                .dstColorBlendFactor = static_cast<::vk::BlendFactor>(attachment.dstColorBlendFactor),
                .colorBlendOp = static_cast<::vk::BlendOp>(attachment.colorBlendOp),
                .srcAlphaBlendFactor = static_cast<::vk::BlendFactor>(attachment.srcAlphaBlendFactor),
                .dstAlphaBlendFactor = static_cast<::vk::BlendFactor>(attachment.dstAlphaBlendFactor),
                .alphaBlendOp = static_cast<::vk::BlendOp>(attachment.alphaBlendOp),
                .colorWriteMask = static_cast<::vk::ColorComponentFlags>(attachment.colorWriteMask.data)
            };
        });

    ::vk::PipelineColorBlendStateCreateInfo blendStateCI{
        .logicOpEnable = key.colorBlendState.logicOpEnabled,
        .logicOp = static_cast<::vk::LogicOp>(key.colorBlendState.logicOp),
        .attachmentCount = static_cast<u32>(colorAttachments.size()),
        .pAttachments = colorAttachments.data(),
        // Blend constants are dynamic state (see RHICommandList::SetBlendConstants).
    };

    std::vector<::vk::Format> attachmentFormats;
    attachmentFormats.reserve(key.renderTargetState.colorFormats.size());
    for (const auto& [format, isSRGB] : key.renderTargetState.colorFormats)
    {
        attachmentFormats.emplace_back(TextureFormatToVulkan(format, isSRGB));
    }

    const ::vk::PipelineRenderingCreateInfoKHR pipelineRenderingCI{
        .colorAttachmentCount = static_cast<u32>(attachmentFormats.size()),
        .pColorAttachmentFormats = attachmentFormats.data(),
        .depthAttachmentFormat = TextureFormatToVulkan(key.renderTargetState.depthStencilFormat, false),
        .stencilAttachmentFormat = FormatUtil::IsDepthAndStencilFormat(key.renderTargetState.depthStencilFormat)
                                       ? TextureFormatToVulkan(key.renderTargetState.depthStencilFormat, false)
                                       : ::vk::Format::eUndefined
    };

    ::vk::PipelineViewportStateCreateInfo viewportStateCI{
        .viewportCount = 0,
        .pViewports = nullptr,
        .scissorCount = 0,
        .pScissors = nullptr,
    };

    ::vk::PipelineDynamicStateCreateInfo dynamicStateInfo{
        .dynamicStateCount = static_cast<u32>(dynamicStates.size()),
        .pDynamicStates = dynamicStates.data(),
    };

    ::vk::GraphicsPipelineCreateInfo graphicsPipelineCI{ .pNext = &pipelineRenderingCI,
                                                         .stageCount = static_cast<u32>(stages.size()),
                                                         .pStages = stages.data(),
                                                         .pVertexInputState = &pipelineVertexInputStateCI,
                                                         .pInputAssemblyState = &inputAssemblyState,
                                                         .pViewportState = &viewportStateCI,
                                                         .pRasterizationState = &rasterCI,
                                                         .pMultisampleState = &multisamplingStateCI,
                                                         .pDepthStencilState = &depthStateCI,
                                                         .pColorBlendState = &blendStateCI,
                                                         .pDynamicState = &dynamicStateInfo,
                                                         .layout = resourceLayout.Impl().GetPipelineLayout(),
                                                         .renderPass = nullptr,
                                                         .subpass = 0,
                                                         .basePipelineHandle = nullptr,
                                                         .basePipelineIndex = -1 };

    graphicsPipeline = VEX_VK_CHECK <<= ctx->device->createGraphicsPipelineUnique(psoCache, graphicsPipelineCI);

    rootSignatureVersion = resourceLayout.version;

    SetDebugName(*ctx, *graphicsPipeline, name.c_str());
}

VkComputePipelineState::VkComputePipelineState(std::string name,
                                               const Key& key,
                                               NonNullPtr<VkGPUContext> ctx,
                                               ::vk::PipelineCache psoCache)
    : RHIComputePipelineState(std::move(name), key)
    , ctx{ ctx }
    , psoCache{ psoCache }
{
}

VkRayTracingPipelineState::VkRayTracingPipelineState(std::string name,
                                                     const Key& key,
                                                     NonNullPtr<VkGPUContext> ctx,
                                                     ::vk::PipelineCache psoCache)
    : RHIRayTracingPipelineState(std::move(name), key)
    , ctx{ ctx }
    , psoCache{ psoCache }
{
}

} // namespace vex::vk

namespace vex
{

RHIRayTracingPipelineState::ShaderTableBuffers RHIRayTracingPipelineState::Compile(
    const RayTracingShaderCollection& shaderCollection, RHIResourceLayout& resourceLayout, RHIAllocator& allocator)
{
    auto& ctx = Impl().ctx;
    auto& psoCache = Impl().psoCache;
    auto& rtPipeline = Impl().rtPipeline;
    auto& rayGenTable = Impl().rayGenTable;
    auto& rayMissTable = Impl().rayMissTable;
    auto& groupHitTable = Impl().groupHitTable;
    auto& rayCallableTable = Impl().rayCallableTable;
    auto CreateShaderModule = [&](const ShaderView& s)
    {
        Span<const byte> shaderCode = s.bytecode;
        ::vk::ShaderModuleCreateInfo shaderModuleCreateInfo{
            .codeSize = shaderCode.size(),
            .pCode = reinterpret_cast<const u32*>(&shaderCode[0]),
        };

        return VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(shaderModuleCreateInfo);
    };

    std::vector<::vk::UniqueShaderModule> modules;
    std::vector<::vk::PipelineShaderStageCreateInfo> stages;
    std::vector<::vk::RayTracingShaderGroupCreateInfoKHR> groups;

    using VkShaderGroupCreateInfo = ::vk::RayTracingShaderGroupCreateInfoKHR;
    auto RegisterShaderStage = [&](const std::vector<ShaderView>& shaders,
                                   ::vk::ShaderStageFlagBits type,
                                   ::vk::RayTracingShaderGroupTypeKHR groupType,
                                   uint32_t VkShaderGroupCreateInfo::* p)
    {
        for (const auto& shader : shaders)
        {
            modules.push_back(CreateShaderModule(shader));

            ::vk::RayTracingShaderGroupCreateInfoKHR group{
                .type = groupType,
            };
            group.*p = stages.size();
            groups.push_back(group);

            stages.push_back({ .stage = type, .module = *modules.back(), .pName = shader.entryPoint.data() });
        }
    };

    RegisterShaderStage(shaderCollection.rayGenerationShaders,
                        ::vk::ShaderStageFlagBits::eRaygenKHR,
                        ::vk::RayTracingShaderGroupTypeKHR::eGeneral,
                        &::vk::RayTracingShaderGroupCreateInfoKHR::generalShader);
    RegisterShaderStage(shaderCollection.rayCallableShaders,
                        ::vk::ShaderStageFlagBits::eCallableKHR,
                        ::vk::RayTracingShaderGroupTypeKHR::eGeneral,
                        &::vk::RayTracingShaderGroupCreateInfoKHR::generalShader);
    RegisterShaderStage(shaderCollection.rayMissShaders,
                        ::vk::ShaderStageFlagBits::eMissKHR,
                        ::vk::RayTracingShaderGroupTypeKHR::eGeneral,
                        &::vk::RayTracingShaderGroupCreateInfoKHR::generalShader);

    for (const auto& group : shaderCollection.hitGroups)
    {
        auto groupType = ::vk::RayTracingShaderGroupTypeKHR::eTrianglesHitGroup;

        u32 closesHitIndex = ::vk::ShaderUnusedKHR, anyHitIndex = ::vk::ShaderUnusedKHR,
            intersectionIndex = ::vk::ShaderUnusedKHR;

        closesHitIndex = modules.size();
        modules.push_back(CreateShaderModule(group.rayClosestHitShader));
        stages.push_back({ .stage = ::vk::ShaderStageFlagBits::eClosestHitKHR,
                           .module = *modules.back(),
                           .pName = group.rayClosestHitShader.entryPoint.data() });

        if (group.rayAnyHitShader)
        {
            anyHitIndex = modules.size();
            modules.push_back(CreateShaderModule(*group.rayAnyHitShader));
            stages.push_back({ .stage = ::vk::ShaderStageFlagBits::eAnyHitKHR,
                               .module = *modules.back(),
                               .pName = group.rayAnyHitShader->entryPoint.data() });
        }

        if (group.rayIntersectionShader)
        {
            // the presence of an intersection shader requires procedural hit group for custom intersection logic
            groupType = ::vk::RayTracingShaderGroupTypeKHR::eProceduralHitGroup;
            intersectionIndex = modules.size();
            modules.push_back(CreateShaderModule(*group.rayIntersectionShader));
            stages.push_back({ .stage = ::vk::ShaderStageFlagBits::eIntersectionKHR,
                               .module = *modules.back(),
                               .pName = group.rayIntersectionShader->entryPoint.data() });
        }

        groups.push_back(::vk::RayTracingShaderGroupCreateInfoKHR{ .type = groupType,
                                                                   .closestHitShader = closesHitIndex,
                                                                   .anyHitShader = anyHitIndex,
                                                                   .intersectionShader = intersectionIndex });
    }

    ::vk::RayTracingPipelineCreateInfoKHR rtPSOCI{
        .stageCount = static_cast<u32>(stages.size()),
        .pStages = stages.data(),
        .groupCount = static_cast<u32>(groups.size()),
        .pGroups = groups.data(),
        .maxPipelineRayRecursionDepth = key.maxRecursionDepth,
        .layout = resourceLayout.Impl().GetPipelineLayout(),
    };
    rtPipeline = VEX_VK_CHECK <<= ctx->device->createRayTracingPipelineKHRUnique({}, psoCache, rtPSOCI);

    auto asProperties =
        ctx->physicalDevice->physicalDevice
            .getProperties2<::vk::PhysicalDeviceProperties2, ::vk::PhysicalDeviceRayTracingPipelinePropertiesKHR>()
            .get<::vk::PhysicalDeviceRayTracingPipelinePropertiesKHR>();

    u32 handleSize = asProperties.shaderGroupHandleSize;

    std::vector<std::byte> groupHandles;
    u32 totalHandlesByteSize = handleSize * groups.size();
    groupHandles.resize(totalHandlesByteSize);
    // Buffer containing all handles for groups in pipeline
    VEX_VK_CHECK << ctx->device->getRayTracingShaderGroupHandlesKHR(*rtPipeline,
                                                                    0,
                                                                    groups.size(),
                                                                    totalHandlesByteSize,
                                                                    groupHandles.data());

    // 0: raygen, 1: raymiss, 2: group (closest hit, any hit and intersect), 3: callable
    std::array<std::vector<void*>, 4> handlesPerShaderType;
    for (int i = 0; i < stages.size(); ++i)
    {
        void* handlePtr = groupHandles.data() + i * handleSize;
        switch (stages[i].stage)
        {
        case ::vk::ShaderStageFlagBits::eRaygenKHR:
            handlesPerShaderType[0].push_back(handlePtr);
            break;
        case ::vk::ShaderStageFlagBits::eMissKHR:
            handlesPerShaderType[1].push_back(handlePtr);
            break;
        case ::vk::ShaderStageFlagBits::eClosestHitKHR:
        case ::vk::ShaderStageFlagBits::eAnyHitKHR:
        case ::vk::ShaderStageFlagBits::eIntersectionKHR:
            handlesPerShaderType[2].push_back(handlePtr);
            break;
        case ::vk::ShaderStageFlagBits::eCallableKHR:
            handlesPerShaderType[3].push_back(handlePtr);
            break;
        default:
            VEX_ASSERT(false, "This should never be reached");
        }
    }

    ShaderTableBuffers oldBuffers;
    if (rayGenTable)
    {
        oldBuffers.push_back(std::move(rayGenTable->shaderTableBuffer));
    }
    if (rayMissTable)
    {
        oldBuffers.push_back(std::move(rayMissTable->shaderTableBuffer));
    }
    if (groupHitTable)
    {
        oldBuffers.push_back(std::move(groupHitTable->shaderTableBuffer));
    }
    if (rayCallableTable)
    {
        oldBuffers.push_back(std::move(rayCallableTable->shaderTableBuffer));
    }

    rayGenTable = vk::VkShaderTable(ctx, allocator, "Ray Gen shader Table", handlesPerShaderType[0]);

    if (!handlesPerShaderType[1].empty())
    {
        rayMissTable = vk::VkShaderTable(ctx, allocator, "Ray Miss shader Table", handlesPerShaderType[1]);
    }

    if (!handlesPerShaderType[2].empty())
    {
        groupHitTable = vk::VkShaderTable(ctx, allocator, "Group Hit shader Table", handlesPerShaderType[2]);
    }

    if (!handlesPerShaderType[3].empty())
    {
        rayCallableTable = vk::VkShaderTable(ctx, allocator, "Ray Callable shader Table", handlesPerShaderType[3]);
    }

    rootSignatureVersion = resourceLayout.version;

    vk::SetDebugName(*ctx, *rtPipeline, name.c_str());

    return oldBuffers;
}

void RHIRayTracingPipelineState::Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    auto& rtPipeline = Impl().rtPipeline;
    // Shader tables are kept, Compile() returns their buffers so that their allocations are correctly freed.
    if (rtPipeline)
    {
        deferredReleases.emplace_back(std::make_unique<vk::VkDeferredRelease>(std::move(rtPipeline)));
    }
}

void RHIComputePipelineState::Compile(const ShaderView& computeShader, RHIResourceLayout& resourceLayout)
{
    auto& ctx = Impl().ctx;
    auto& psoCache = Impl().psoCache;
    auto& computePipeline = Impl().computePipeline;
    Span<const byte> shaderCode = computeShader.bytecode;
    ::vk::ShaderModuleCreateInfo shaderModulecreateInfo{
        .codeSize = shaderCode.size(),
        .pCode = reinterpret_cast<const u32*>(&shaderCode[0]),
    };

    auto computeShaderModule = VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(shaderModulecreateInfo);

    std::string computeShaderEntryPoint{ computeShader.entryPoint };

    ::vk::ComputePipelineCreateInfo computePipelineCreateInfo{
        .stage =
            ::vk::PipelineShaderStageCreateInfo{
                .stage = ::vk::ShaderStageFlagBits::eCompute,
                .module = *computeShaderModule,
                .pName = computeShaderEntryPoint.c_str(),
            },
        .layout = resourceLayout.Impl().GetPipelineLayout(),
    };

    computePipeline = VEX_VK_CHECK <<= ctx->device->createComputePipelineUnique(psoCache, computePipelineCreateInfo);

    rootSignatureVersion = resourceLayout.version;

    vk::SetDebugName(*ctx, *computePipeline, name.c_str());
}

void RHIComputePipelineState::Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    auto& computePipeline = Impl().computePipeline;
    if (computePipeline)
    {
        deferredReleases.emplace_back(std::make_unique<vk::VkDeferredRelease>(std::move(computePipeline)));
    }
}

void RHIGraphicsPipelineState::Compile(const ShaderView& vertexShader,
                                       const ShaderView* pixelShader,
                                       RHIResourceLayout& resourceLayout)
{
    auto& ctx = Impl().ctx;
    ::vk::ShaderModuleCreateInfo vsShaderModuleCreateInfo = {
        .codeSize = vertexShader.bytecode.size(),
        .pCode = reinterpret_cast<const u32*>(vertexShader.bytecode.data()),
    };

    std::optional<::vk::ShaderModuleCreateInfo> psShaderModuleCreateInfo;

    if (pixelShader)
    {
        psShaderModuleCreateInfo = {
            .codeSize = pixelShader->bytecode.size(),
            .pCode = reinterpret_cast<const u32*>(pixelShader->bytecode.data()),
        };
    }

    auto vsShaderModule = VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(vsShaderModuleCreateInfo);
    auto psShaderModule = pixelShader
                              ? VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(*psShaderModuleCreateInfo)
                              : ::vk::UniqueShaderModule{};

    std::string vertexShaderEntryPoint{ vertexShader.entryPoint };
    std::optional<std::string> pixelShaderEntryPoint{ pixelShader ? std::optional{ pixelShader->entryPoint }
                                                                  : std::nullopt };

    InlineVector<::vk::PipelineShaderStageCreateInfo, 2> stages;
    stages.push_back(::vk::PipelineShaderStageCreateInfo{ .stage = ::vk::ShaderStageFlagBits::eVertex,
                                                          .module = *vsShaderModule,
                                                          .pName = vertexShaderEntryPoint.c_str() });
    if (pixelShader)
    {
        stages.push_back(::vk::PipelineShaderStageCreateInfo{ .stage = ::vk::ShaderStageFlagBits::eFragment,
                                                              .module = *psShaderModule,
                                                              .pName = pixelShaderEntryPoint->c_str() });
    }

    static constexpr std::array dynamicStates = {
        ::vk::DynamicState::eViewportWithCount, ::vk::DynamicState::eScissorWithCount,
        ::vk::DynamicState::ePrimitiveTopology, ::vk::DynamicState::ePrimitiveRestartEnable,
        ::vk::DynamicState::eBlendConstants,    ::vk::DynamicState::eStencilReference,
        ::vk::DynamicState::eDepthBounds,
    };

    Impl().CreateGraphicsPipeline(resourceLayout, stages, dynamicStates);
}

void RHIGraphicsPipelineState::Compile(const ShaderView& meshShader,
                                       const ShaderView* amplificationShader,
                                       const ShaderView* pixelShader,
                                       RHIResourceLayout& resourceLayout)
{
    auto& ctx = Impl().ctx;
    ::vk::ShaderModuleCreateInfo msShaderModuleCreateInfo{
        .codeSize = meshShader.bytecode.size(),
        .pCode = reinterpret_cast<const u32*>(meshShader.bytecode.data()),
    };

    std::optional<::vk::ShaderModuleCreateInfo> asShaderModuleCreateInfo;
    if (amplificationShader != nullptr)
    {
        asShaderModuleCreateInfo = ::vk::ShaderModuleCreateInfo{
            .codeSize = amplificationShader->bytecode.size(),
            .pCode = reinterpret_cast<const u32*>(amplificationShader->bytecode.data()),
        };
    }

    std::optional<::vk::ShaderModuleCreateInfo> psShaderModuleCreateInfo;
    if (pixelShader)
    {
        psShaderModuleCreateInfo = ::vk::ShaderModuleCreateInfo{
            .codeSize = pixelShader->bytecode.size(),
            .pCode = reinterpret_cast<const u32*>(pixelShader->bytecode.data()),
        };
    };

    auto msShaderModule = VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(msShaderModuleCreateInfo);
    auto asShaderModule = asShaderModuleCreateInfo
                              ? VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(*asShaderModuleCreateInfo)
                              : ::vk::UniqueShaderModule{};
    auto psShaderModule = psShaderModuleCreateInfo
                              ? VEX_VK_CHECK <<= ctx->device->createShaderModuleUnique(*psShaderModuleCreateInfo)
                              : ::vk::UniqueShaderModule{};

    std::string meshShaderEntryPoint{ meshShader.entryPoint };
    std::optional<std::string> amplificationShaderEntryPoint{ amplificationShader != nullptr
                                                                  ? std::optional{ amplificationShader->entryPoint }
                                                                  : std::nullopt };
    std::optional<std::string> pixelShaderEntryPoint{ pixelShader != nullptr ? std::optional{ pixelShader->entryPoint }
                                                                             : std::nullopt };

    InlineVector<::vk::PipelineShaderStageCreateInfo, 3> stages{
        ::vk::PipelineShaderStageCreateInfo{ .stage = ::vk::ShaderStageFlagBits::eMeshEXT,
                                             .module = *msShaderModule,
                                             .pName = meshShaderEntryPoint.c_str() },
    };

    if (pixelShader != nullptr)
    {
        stages.push_back(::vk::PipelineShaderStageCreateInfo{ .stage = ::vk::ShaderStageFlagBits::eFragment,
                                                              .module = *psShaderModule,
                                                              .pName = pixelShaderEntryPoint->c_str() });
    }

    if (amplificationShader != nullptr)
    {
        stages.push_back(::vk::PipelineShaderStageCreateInfo{ .stage = ::vk::ShaderStageFlagBits::eTaskEXT,
                                                              .module = *asShaderModule,
                                                              .pName = amplificationShaderEntryPoint->c_str() });
    }

    static constexpr std::array dynamicStates = {
        ::vk::DynamicState::eViewportWithCount, ::vk::DynamicState::eScissorWithCount,
        ::vk::DynamicState::eBlendConstants,    ::vk::DynamicState::eStencilReference,
        ::vk::DynamicState::eDepthBounds,
    };

    Impl().CreateGraphicsPipeline(resourceLayout, stages, dynamicStates);
}

void RHIGraphicsPipelineState::Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    auto& graphicsPipeline = Impl().graphicsPipeline;
    if (graphicsPipeline)
    {
        deferredReleases.emplace_back(std::make_unique<vk::VkDeferredRelease>(std::move(graphicsPipeline)));
    }
}

std::size_t RHIGraphicsPipelineState::Hasher::operator()(const Key& key) const
{
    // TODO(https://trello.com/c/2KeJ2cXy): Determine which keys are not needed in Vulkan.
    // I'll let @alexandreLBarrett handle this since you implemented the Vk graphics code.
    std::size_t seed = 0;
    VEX_HASH_COMBINE(seed, key.vertexShader);
    VEX_HASH_COMBINE(seed, key.pixelShader);
    VEX_HASH_COMBINE(seed, key.meshShader);
    VEX_HASH_COMBINE(seed, key.amplificationShader);
    // Input assembly is bound dynamically.
    VEX_HASH_COMBINE(seed, key.rasterizerState);
    VEX_HASH_COMBINE(seed, key.depthStencilState);
    VEX_HASH_COMBINE(seed, key.colorBlendState);
    VEX_HASH_COMBINE(seed, key.renderTargetState);
    return seed;
}

} // namespace vex
