#include "DX12PipelineState.h"

#include <Vex/Core/GraphicsPipeline.h>
#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/ShaderView.h>

#include <Vex/RHI/DX12/DX12AccelerationStructure.h>
#include <Vex/RHI/DX12/DX12DeferredRelease.h>
#include <Vex/RHI/DX12/DX12Formats.h>
#include <Vex/RHI/DX12/DX12GraphicsPipeline.h>
#include <Vex/RHI/DX12/DX12PipelineState.h>
#include <Vex/RHI/DX12/DX12ResourceLayout.h>
#include <Vex/RHI/DX12/DX12Texture.h>

namespace vex::dx12
{

namespace DX12GraphicsPipeline_Internal
{

static void PrintStateObjectDesc(const D3D12_STATE_OBJECT_DESC* desc)
{
    std::wstringstream wstr;
    wstr << L"\n";
    wstr << L"--------------------------------------------------------------------\n";
    wstr << L"| D3D12 State Object 0x" << static_cast<const void*>(desc) << L": ";
    if (desc->Type == D3D12_STATE_OBJECT_TYPE_COLLECTION)
        wstr << L"Collection\n";
    if (desc->Type == D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE)
        wstr << L"Raytracing Pipeline\n";

    auto ExportTree = [](UINT depth, UINT numExports, const D3D12_EXPORT_DESC* exports)
    {
        std::wostringstream woss;
        for (UINT i = 0; i < numExports; i++)
        {
            woss << L"|";
            if (depth > 0)
            {
                for (UINT j = 0; j < 2 * depth - 1; j++)
                    woss << L" ";
            }
            woss << L" [" << i << L"]: ";
            if (exports[i].ExportToRename)
                woss << exports[i].ExportToRename << L" --> ";
            woss << exports[i].Name << L"\n";
        }
        return woss.str();
    };

    for (UINT i = 0; i < desc->NumSubobjects; i++)
    {
        wstr << L"| [" << i << L"]: ";
        switch (desc->pSubobjects[i].Type)
        {
        case D3D12_STATE_SUBOBJECT_TYPE_GLOBAL_ROOT_SIGNATURE:
            wstr << L"Global Root Signature 0x" << desc->pSubobjects[i].pDesc << L"\n";
            break;
        case D3D12_STATE_SUBOBJECT_TYPE_LOCAL_ROOT_SIGNATURE:
            wstr << L"Local Root Signature 0x" << desc->pSubobjects[i].pDesc << L"\n";
            break;
        case D3D12_STATE_SUBOBJECT_TYPE_NODE_MASK:
            wstr << L"Node Mask: 0x" << std::hex << std::setfill(L'0') << std::setw(8)
                 << *static_cast<const UINT*>(desc->pSubobjects[i].pDesc) << std::setw(0) << std::dec << L"\n";
            break;
        case D3D12_STATE_SUBOBJECT_TYPE_DXIL_LIBRARY:
        {
            wstr << L"DXIL Library 0x";
            auto lib = static_cast<const D3D12_DXIL_LIBRARY_DESC*>(desc->pSubobjects[i].pDesc);
            wstr << lib->DXILLibrary.pShaderBytecode << L", " << lib->DXILLibrary.BytecodeLength << L" bytes\n";
            wstr << ExportTree(1, lib->NumExports, lib->pExports);
            break;
        }
        case D3D12_STATE_SUBOBJECT_TYPE_EXISTING_COLLECTION:
        {
            wstr << L"Existing Library 0x";
            auto collection = static_cast<const D3D12_EXISTING_COLLECTION_DESC*>(desc->pSubobjects[i].pDesc);
            wstr << collection->pExistingCollection << L"\n";
            wstr << ExportTree(1, collection->NumExports, collection->pExports);
            break;
        }
        case D3D12_STATE_SUBOBJECT_TYPE_SUBOBJECT_TO_EXPORTS_ASSOCIATION:
        {
            wstr << L"Subobject to Exports Association (Subobject [";
            auto association = static_cast<const D3D12_SUBOBJECT_TO_EXPORTS_ASSOCIATION*>(desc->pSubobjects[i].pDesc);
            UINT index = static_cast<UINT>(association->pSubobjectToAssociate - desc->pSubobjects);
            wstr << index << L"])\n";
            for (UINT j = 0; j < association->NumExports; j++)
            {
                wstr << L"|  [" << j << L"]: " << association->pExports[j] << L"\n";
            }
            break;
        }
        case D3D12_STATE_SUBOBJECT_TYPE_DXIL_SUBOBJECT_TO_EXPORTS_ASSOCIATION:
        {
            wstr << L"DXIL Subobjects to Exports Association (";
            auto association =
                static_cast<const D3D12_DXIL_SUBOBJECT_TO_EXPORTS_ASSOCIATION*>(desc->pSubobjects[i].pDesc);
            wstr << association->SubobjectToAssociate << L")\n";
            for (UINT j = 0; j < association->NumExports; j++)
            {
                wstr << L"|  [" << j << L"]: " << association->pExports[j] << L"\n";
            }
            break;
        }
        case D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_SHADER_CONFIG:
        {
            wstr << L"Raytracing Shader Config\n";
            auto config = static_cast<const D3D12_RAYTRACING_SHADER_CONFIG*>(desc->pSubobjects[i].pDesc);
            wstr << L"|  [0]: Max Payload Size: " << config->MaxPayloadSizeInBytes << L" bytes\n";
            wstr << L"|  [1]: Max Attribute Size: " << config->MaxAttributeSizeInBytes << L" bytes\n";
            break;
        }
        case D3D12_STATE_SUBOBJECT_TYPE_RAYTRACING_PIPELINE_CONFIG:
        {
            wstr << L"Raytracing Pipeline Config\n";
            auto config = static_cast<const D3D12_RAYTRACING_PIPELINE_CONFIG*>(desc->pSubobjects[i].pDesc);
            wstr << L"|  [0]: Max Recursion Depth: " << config->MaxTraceRecursionDepth << L"\n";
            break;
        }
        case D3D12_STATE_SUBOBJECT_TYPE_HIT_GROUP:
        {
            wstr << L"Hit Group (";
            auto hitGroup = static_cast<const D3D12_HIT_GROUP_DESC*>(desc->pSubobjects[i].pDesc);
            wstr << (hitGroup->HitGroupExport ? hitGroup->HitGroupExport : L"[none]") << L")\n";
            wstr << L"|  [0]: Any Hit Import: "
                 << (hitGroup->AnyHitShaderImport ? hitGroup->AnyHitShaderImport : L"[none]") << L"\n";
            wstr << L"|  [1]: Closest Hit Import: "
                 << (hitGroup->ClosestHitShaderImport ? hitGroup->ClosestHitShaderImport : L"[none]") << L"\n";
            wstr << L"|  [2]: Intersection Import: "
                 << (hitGroup->IntersectionShaderImport ? hitGroup->IntersectionShaderImport : L"[none]") << L"\n";
            break;
        }
        default:
        {
            break;
        }
        }
        wstr << L"|--------------------------------------------------------------------\n";
    }
    wstr << L"\n";
    VEX_LOG(Warning, "Desc: {}", PlatformUtil::WStringToString(wstr.str()));
}

} // namespace DX12GraphicsPipeline_Internal

DX12GraphicsPipelineState::DX12GraphicsPipelineState(NonNullPtr<DX12GPUContext> ctx, std::string name, const Key& key)
    : RHIGraphicsPipelineState(std::move(name), key)
    , ctx(ctx)
{
}

CD3DX12_PIPELINE_STATE_STREAM6 DX12GraphicsPipelineState::CreatePipelineStateStream(
    const RHIResourceLayout& resourceLayout) const
{
    using namespace GraphicsPipeline;

    D3D12_INDEX_BUFFER_STRIP_CUT_VALUE stripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;
    if (key.inputAssembly.primitiveRestartEnabled)
    {
        stripCutValue = key.restartIndexFormat == IndexFormat::U16 ? D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_0xFFFF
                                                                   : D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_0xFFFFFFFF;
    }

    const std::array<DXGI_FORMAT, GMaxSimultaneousRenderTargetCount> rtvFormats =
        GetRTVFormatsFromRenderTargetState(key.renderTargetState);
    // SRGB formats for depth stencil makes no sense.
    static constexpr bool AllowSRGBFormat = false;

    CD3DX12_PIPELINE_STATE_STREAM6 stream;
    stream.pRootSignature = resourceLayout.Impl().GetRootSignature().Get();
    stream.IBStripCutValue = stripCutValue;
    stream.PrimitiveTopologyType = GetDX12PrimitiveTopologyTypeFromInputAssembly(key.inputAssembly);
    stream.BlendState = GetDX12BlendStateFromColorBlendState(ctx, key.colorBlendState);
    stream.DepthStencilState = GetDX12DepthStencilStateFromDepthStencilState(ctx, key.depthStencilState);
    stream.DSVFormat = TextureFormatToDXGI(key.renderTargetState.depthStencilFormat, AllowSRGBFormat);
    stream.RasterizerState = GetDX12RasterizerStateFromRasterizerState(key.rasterizerState);
    stream.RTVFormats =
        CD3DX12_RT_FORMAT_ARRAY(rtvFormats.data(), GetNumRenderTargetsFromRenderTargetState(key.renderTargetState));
    return stream;
}

void DX12GraphicsPipelineState::CreatePipelineState(CD3DX12_PIPELINE_STATE_STREAM6& stream,
                                                    const RHIResourceLayout& resourceLayout)
{
    const D3D12_PIPELINE_STATE_STREAM_DESC streamDesc{
        .SizeInBytes = sizeof(stream),
        .pPipelineStateSubobjectStream = &stream,
    };
    chk << ctx->device->CreatePipelineState(&streamDesc, IID_PPV_ARGS(&graphicsPSO));

    // Update versions for staleness purposes.
    rootSignatureVersion = resourceLayout.version;

    if (ctx->settings->creation.enableNamedGPUResources)
    {
        chk << graphicsPSO->SetName(PlatformUtil::StringToWString(name).c_str());
    }
}

DX12ComputePipelineState::DX12ComputePipelineState(NonNullPtr<DX12GPUContext> ctx, std::string name, const Key& key)
    : RHIComputePipelineState(std::move(name), key)
    , ctx(ctx)
{
}

DX12RayTracingPipelineState::DX12RayTracingPipelineState(NonNullPtr<DX12GPUContext> ctx,
                                                         std::string name,
                                                         const Key& key)
    : RHIRayTracingPipelineState(std::move(name), key)
    , ctx(ctx)
{
}

void DX12RayTracingPipelineState::PrepareDispatchRays(D3D12_DISPATCH_RAYS_DESC& dispatchRaysDesc,
                                                      const TraceRaysDesc& rayTracingArgs) const
{
    if (rayGenerationShaderTable)
    {
        dispatchRaysDesc.RayGenerationShaderRecord =
            rayGenerationShaderTable->GetVirtualAddressRange(rayTracingArgs.rayGenShaderIndex);
    }
    if (rayMissShaderTable)
    {
        dispatchRaysDesc.MissShaderTable =
            rayMissShaderTable->GetVirtualAddressRangeAndStride(rayTracingArgs.rayMissShaderIndex);
    }
    if (hitGroupShaderTable)
    {
        dispatchRaysDesc.HitGroupTable =
            hitGroupShaderTable->GetVirtualAddressRangeAndStride(rayTracingArgs.hitGroupShaderIndex);
    }
    if (rayCallableShaderTable)
    {
        dispatchRaysDesc.CallableShaderTable =
            rayCallableShaderTable->GetVirtualAddressRangeAndStride(rayTracingArgs.rayCallableShaderIndex);
    }
}

void DX12RayTracingPipelineState::GenerateIdentifiers(const RayTracingShaderCollection& shaderCollection)
{
    ComPtr<ID3D12StateObjectProperties> stateObjectProperties;
    chk << stateObject->QueryInterface(IID_PPV_ARGS(&stateObjectProperties));

    for (const ShaderView& rayGenShader : shaderCollection.rayGenerationShaders)
    {
        void* identifier = stateObjectProperties->GetShaderIdentifier(
            PlatformUtil::StringToWString(std::string(rayGenShader.entryPoint)).c_str());
        VEX_ASSERT(identifier != nullptr, "Unable to use null RTPSO shader identifier...");
        rayGenerationIdentifiers.push_back(identifier);
    }

    for (const ShaderView& missShader : shaderCollection.rayMissShaders)
    {
        void* identifier = stateObjectProperties->GetShaderIdentifier(
            PlatformUtil::StringToWString(std::string(missShader.entryPoint)).c_str());
        VEX_ASSERT(identifier != nullptr, "Unable to use null RTPSO shader identifier...");
        rayMissIdentifiers.push_back(identifier);
    }

    for (const HitGroup& hitGroupData : shaderCollection.hitGroups)
    {
        void* identifier =
            stateObjectProperties->GetShaderIdentifier(PlatformUtil::StringToWString(hitGroupData.name).c_str());
        VEX_ASSERT(identifier != nullptr, "Unable to use null RTPSO shader identifier...");
        hitGroupIdentifiers.push_back(identifier);
    }

    for (const ShaderView& callableShader : shaderCollection.rayCallableShaders)
    {
        void* identifier = stateObjectProperties->GetShaderIdentifier(
            PlatformUtil::StringToWString(std::string(callableShader.entryPoint)).c_str());
        VEX_ASSERT(identifier != nullptr, "Unable to use null RTPSO shader identifier...");
        rayCallableIdentifiers.push_back(identifier);
    }
}

DX12RayTracingPipelineState::ShaderTableBuffers DX12RayTracingPipelineState::CreateShaderTables(RHIAllocator& allocator)
{
    ShaderTableBuffers oldBuffers;
    if (rayGenerationShaderTable.has_value())
    {
        oldBuffers.push_back(std::move(rayGenerationShaderTable->buffer));
    }
    if (rayMissShaderTable.has_value())
    {
        oldBuffers.push_back(std::move(rayMissShaderTable->buffer));
    }
    if (hitGroupShaderTable.has_value())
    {
        oldBuffers.push_back(std::move(hitGroupShaderTable->buffer));
    }
    if (rayCallableShaderTable.has_value())
    {
        oldBuffers.push_back(std::move(rayCallableShaderTable->buffer));
    }

    // Ray-gen is the only mandatory stage.
    rayGenerationShaderTable = DX12ShaderTable(ctx, "RayGenerationShaderTable", allocator, rayGenerationIdentifiers);

    if (!rayMissIdentifiers.empty())
    {
        rayMissShaderTable = DX12ShaderTable(ctx, "RayMissShadersTable", allocator, rayMissIdentifiers);
    }

    if (!hitGroupIdentifiers.empty())
    {
        hitGroupShaderTable = DX12ShaderTable(ctx, "HitGroupShadersTable", allocator, hitGroupIdentifiers);
    }

    if (!rayCallableIdentifiers.empty())
    {
        rayCallableShaderTable = DX12ShaderTable(ctx, "RayCallableShadersTable", allocator, rayCallableIdentifiers);
    }

    return oldBuffers;
}

} // namespace vex::dx12

namespace vex
{

RHIRayTracingPipelineState::ShaderTableBuffers RHIRayTracingPipelineState::Compile(
    const RayTracingShaderCollection& shaderCollection, RHIResourceLayout& resourceLayout, RHIAllocator& allocator)
{
    auto& ctx = Impl().ctx;
    auto& stateObject = Impl().stateObject;
    CD3DX12_STATE_OBJECT_DESC raytracingPipeline{ D3D12_STATE_OBJECT_TYPE_RAYTRACING_PIPELINE };

    // Ray generation shaders
    for (const ShaderView& rayGenShaders : shaderCollection.rayGenerationShaders)
    {
        CD3DX12_DXIL_LIBRARY_SUBOBJECT* rayGenerationLib =
            raytracingPipeline.CreateSubobject<CD3DX12_DXIL_LIBRARY_SUBOBJECT>();
        D3D12_SHADER_BYTECODE rayGenBC =
            CD3DX12_SHADER_BYTECODE{ rayGenShaders.bytecode.data(), rayGenShaders.bytecode.size() };
        rayGenerationLib->SetDXILLibrary(&rayGenBC);
        rayGenerationLib->DefineExport(PlatformUtil::StringToWString(std::string(rayGenShaders.entryPoint)).c_str());
    }

    // Ray miss shaders
    for (const ShaderView& missShader : shaderCollection.rayMissShaders)
    {
        CD3DX12_DXIL_LIBRARY_SUBOBJECT* missLib = raytracingPipeline.CreateSubobject<CD3DX12_DXIL_LIBRARY_SUBOBJECT>();
        D3D12_SHADER_BYTECODE missBC = { missShader.bytecode.data(), missShader.bytecode.size() };
        missLib->SetDXILLibrary(&missBC);
        missLib->DefineExport(PlatformUtil::StringToWString(std::string(missShader.entryPoint)).c_str());
    }

    // Hit group shaders
    for (const auto& [name, rayClosestHitShader, rayAnyHitShader, rayIntersectionShader] : shaderCollection.hitGroups)
    {
        CD3DX12_HIT_GROUP_SUBOBJECT* hitGroupSubObj = raytracingPipeline.CreateSubobject<CD3DX12_HIT_GROUP_SUBOBJECT>();

        // Set the hit group name
        std::wstring hitGroupName = PlatformUtil::StringToWString(name);
        hitGroupSubObj->SetHitGroupExport(hitGroupName.c_str());

        // Set hit group type (triangles vs procedural)
        D3D12_HIT_GROUP_TYPE hitGroupType = rayIntersectionShader.has_value()
                                                ? D3D12_HIT_GROUP_TYPE_PROCEDURAL_PRIMITIVE
                                                : D3D12_HIT_GROUP_TYPE_TRIANGLES;
        hitGroupSubObj->SetHitGroupType(hitGroupType);

        // Closest hit shader
        {
            CD3DX12_DXIL_LIBRARY_SUBOBJECT* closestHitLib =
                raytracingPipeline.CreateSubobject<CD3DX12_DXIL_LIBRARY_SUBOBJECT>();
            D3D12_SHADER_BYTECODE closestHitBC = { rayClosestHitShader.bytecode.data(),
                                                   rayClosestHitShader.bytecode.size() };
            closestHitLib->SetDXILLibrary(&closestHitBC);
            closestHitLib->DefineExport(
                PlatformUtil::StringToWString(std::string(rayClosestHitShader.entryPoint)).c_str());
            hitGroupSubObj->SetClosestHitShaderImport(
                PlatformUtil::StringToWString(std::string(rayClosestHitShader.entryPoint)).c_str());
        }

        // Any hit shader
        if (rayAnyHitShader)
        {
            CD3DX12_DXIL_LIBRARY_SUBOBJECT* anyHitLib =
                raytracingPipeline.CreateSubobject<CD3DX12_DXIL_LIBRARY_SUBOBJECT>();
            D3D12_SHADER_BYTECODE anyHitBC = { rayAnyHitShader.value().bytecode.data(),
                                               rayAnyHitShader.value().bytecode.size() };
            anyHitLib->SetDXILLibrary(&anyHitBC);
            anyHitLib->DefineExport(
                PlatformUtil::StringToWString(std::string(rayAnyHitShader.value().entryPoint)).c_str());
            hitGroupSubObj->SetAnyHitShaderImport(
                PlatformUtil::StringToWString(std::string(rayAnyHitShader.value().entryPoint)).c_str());
        }

        // Ray intersection shader
        if (rayIntersectionShader)
        {
            CD3DX12_DXIL_LIBRARY_SUBOBJECT* intersectionLib =
                raytracingPipeline.CreateSubobject<CD3DX12_DXIL_LIBRARY_SUBOBJECT>();
            D3D12_SHADER_BYTECODE intersectionBC = { rayIntersectionShader.value().bytecode.data(),
                                                     rayIntersectionShader.value().bytecode.size() };
            intersectionLib->SetDXILLibrary(&intersectionBC);
            intersectionLib->DefineExport(
                PlatformUtil::StringToWString(std::string(rayIntersectionShader.value().entryPoint)).c_str());
            hitGroupSubObj->SetIntersectionShaderImport(
                PlatformUtil::StringToWString(std::string(rayIntersectionShader.value().entryPoint)).c_str());
        }
    }

    // Ray callable shaders
    for (const ShaderView& callableShader : shaderCollection.rayCallableShaders)
    {
        CD3DX12_DXIL_LIBRARY_SUBOBJECT* callableLib =
            raytracingPipeline.CreateSubobject<CD3DX12_DXIL_LIBRARY_SUBOBJECT>();
        D3D12_SHADER_BYTECODE intersectionBC = { callableShader.bytecode.data(), callableShader.bytecode.size() };
        callableLib->SetDXILLibrary(&intersectionBC);
        callableLib->DefineExport(PlatformUtil::StringToWString(std::string(callableShader.entryPoint)).c_str());
    }

    // Shader Config - defines payload and attribute sizes
    CD3DX12_RAYTRACING_SHADER_CONFIG_SUBOBJECT* shaderConfig =
        raytracingPipeline.CreateSubobject<CD3DX12_RAYTRACING_SHADER_CONFIG_SUBOBJECT>();
    u32 payloadSize = key.maxPayloadByteSize;     // e.g., sizeof(RayPayload)
    u32 attributeSize = key.maxAttributeByteSize; // e.g., sizeof(BuiltInTriangleIntersectionAttributes) = 8 bytes
    shaderConfig->Config(payloadSize, attributeSize);

    // Use global root signature in resourceLayout.
    CD3DX12_GLOBAL_ROOT_SIGNATURE_SUBOBJECT* globalRootSignature =
        raytracingPipeline.CreateSubobject<CD3DX12_GLOBAL_ROOT_SIGNATURE_SUBOBJECT>();
    globalRootSignature->SetRootSignature(resourceLayout.Impl().GetRootSignature().Get());

    // Pipeline Config - defines max trace recursion depth (using 0 when calling TraceRay in the shader will cause an
    // instant GPU hang).
    CD3DX12_RAYTRACING_PIPELINE_CONFIG_SUBOBJECT* pipelineConfig =
        raytracingPipeline.CreateSubobject<CD3DX12_RAYTRACING_PIPELINE_CONFIG_SUBOBJECT>();
    u32 maxTraceRecursionDepth = key.maxRecursionDepth;
    pipelineConfig->Config(maxTraceRecursionDepth);

#define VEX_DX12_OUTPUT_RT_PSO_DESC 0
#if VEX_DX12_OUTPUT_RT_PSO_DESC
    // Debugs the state of the SBT DXIL library.
    // Sourced from MSFT's D3D12RaytracingHelloWorld sample.
    dx12::DX12GraphicsPipeline_Internal::PrintStateObjectDesc(
        raytracingPipeline.operator const D3D12_STATE_OBJECT_DESC*());
#endif

    chk << ctx->device->CreateStateObject(raytracingPipeline, IID_PPV_ARGS(&stateObject));

    Impl().GenerateIdentifiers(shaderCollection);

    ShaderTableBuffers oldShaderTables = Impl().CreateShaderTables(allocator);

    rootSignatureVersion = resourceLayout.version;

    if (ctx->settings->creation.enableNamedGPUResources)
    {
        chk << stateObject->SetName(PlatformUtil::StringToWString(name).c_str());
    }

    return oldShaderTables;
}

void RHIRayTracingPipelineState::Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    auto& stateObject = Impl().stateObject;
    // Shader tables are kept, Compile() returns their buffers so that their allocations are correctly freed.
    if (stateObject)
    {
        deferredReleases.emplace_back(std::make_unique<dx12::DX12DeferredRelease>(std::move(stateObject)));
    }
}

void RHIComputePipelineState::Compile(const ShaderView& computeShader, RHIResourceLayout& resourceLayout)
{
    auto& ctx = Impl().ctx;
    auto& computePSO = Impl().computePSO;
    const auto blob = computeShader.bytecode;
    D3D12_COMPUTE_PIPELINE_STATE_DESC desc{
        .pRootSignature = resourceLayout.Impl().GetRootSignature().Get(),
        .CS = CD3DX12_SHADER_BYTECODE(blob.data(), blob.size()),
        .NodeMask = 0,
        .Flags = D3D12_PIPELINE_STATE_FLAG_NONE,
    };
    chk << ctx->device->CreateComputePipelineState(&desc, IID_PPV_ARGS(&computePSO));

    // Update versions for staleness purposes.
    rootSignatureVersion = resourceLayout.version;

    if (ctx->settings->creation.enableNamedGPUResources)
    {
        chk << computePSO->SetName(PlatformUtil::StringToWString(name).c_str());
    }
}

void RHIComputePipelineState::Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    auto& computePSO = Impl().computePSO;
    if (computePSO)
    {
        deferredReleases.emplace_back(std::make_unique<dx12::DX12DeferredRelease>(std::move(computePSO)));
    }
}

void RHIGraphicsPipelineState::Compile(const ShaderView& vertexShader,
                                       const ShaderView* pixelShader,
                                       RHIResourceLayout& resourceLayout)
{
    CD3DX12_PIPELINE_STATE_STREAM6 stream = Impl().CreatePipelineStateStream(resourceLayout);
    stream.VS = CD3DX12_SHADER_BYTECODE(vertexShader.bytecode.data(), vertexShader.bytecode.size());
    if (pixelShader)
    {
        stream.PS = CD3DX12_SHADER_BYTECODE(pixelShader->bytecode.data(), pixelShader->bytecode.size());
    }
    Impl().CreatePipelineState(stream, resourceLayout);
}

void RHIGraphicsPipelineState::Compile(const ShaderView& meshShader,
                                       const ShaderView* amplificationShader,
                                       const ShaderView* pixelShader,
                                       RHIResourceLayout& resourceLayout)
{
    CD3DX12_PIPELINE_STATE_STREAM6 stream = Impl().CreatePipelineStateStream(resourceLayout);
    stream.MS = CD3DX12_SHADER_BYTECODE(meshShader.bytecode.data(), meshShader.bytecode.size());
    if (amplificationShader)
    {
        stream.AS = CD3DX12_SHADER_BYTECODE(amplificationShader->bytecode.data(), amplificationShader->bytecode.size());
    }
    if (pixelShader)
    {
        stream.PS = CD3DX12_SHADER_BYTECODE(pixelShader->bytecode.data(), pixelShader->bytecode.size());
    }
    Impl().CreatePipelineState(stream, resourceLayout);
}

void RHIGraphicsPipelineState::Cleanup(std::vector<std::unique_ptr<RHIObject>>& deferredReleases)
{
    auto& graphicsPSO = Impl().graphicsPSO;
    if (graphicsPSO)
    {
        deferredReleases.emplace_back(std::make_unique<dx12::DX12DeferredRelease>(std::move(graphicsPSO)));
    }
}

std::size_t RHIGraphicsPipelineState::Hasher::operator()(const Key& key) const
{
    std::size_t seed = 0;
    VEX_HASH_COMBINE(seed, key.vertexShader);
    VEX_HASH_COMBINE(seed, key.pixelShader);
    VEX_HASH_COMBINE(seed, key.meshShader);
    VEX_HASH_COMBINE(seed, key.amplificationShader);
    VEX_HASH_COMBINE(seed, key.inputAssembly);
    VEX_HASH_COMBINE(seed, key.restartIndexFormat);
    VEX_HASH_COMBINE(seed, key.rasterizerState);
    VEX_HASH_COMBINE(seed, key.depthStencilState);
    VEX_HASH_COMBINE(seed, key.colorBlendState);
    VEX_HASH_COMBINE(seed, key.renderTargetState);
    return seed;
}

} // namespace vex
