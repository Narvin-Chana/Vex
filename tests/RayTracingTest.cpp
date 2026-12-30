#include "VexTest.h"

#include <span>

using namespace vex;

struct RTTestFixture : public RTVexTest
{
    using Vertex = std::array<float, 3>;

    Buffer triangleVertexBuffer;
    Buffer triangleIndexBuffer;
    Buffer outputBuffer;
    AccelerationStructure triangleBLAS;
    AccelerationStructure triangleTLAS;

    struct ConstantData
    {
        BindlessHandle tlas;
        BindlessHandle output;
    } data;

    void SetUp() override
    {
        RTVexTest::SetUp();
        if (IsSkipped())
        {
            return;
        }

        triangleBLAS = graphics.CreateAccelerationStructure(AccelerationStructureDesc{ .name = "Triangle BLAS",
                                                                                       .type = ASType::BottomLevel,
                                                                                       .buildFlags = ASBuild::None });
        triangleTLAS = graphics.CreateAccelerationStructure(AccelerationStructureDesc{ .name = "Triangle TLAS",
                                                                                       .type = ASType::TopLevel,
                                                                                       .buildFlags = ASBuild::None });

        auto ctx = graphics.CreateCommandContext(QueueType::Compute);
        const BufferDesc vbDesc = BufferDesc::CreateVertexBufferDesc("RT Triangle Vertex Buffer",
                                                                     sizeof(Vertex) * TriangleVerts.size(),
                                                                     true);
        triangleVertexBuffer = graphics.CreateBuffer(vbDesc);

        const BufferDesc ibDesc = BufferDesc::CreateIndexBufferDesc("RT Triangle Index Buffer",
                                                                    sizeof(u32) * TriangleIndices.size(),
                                                                    false,
                                                                    true);
        triangleIndexBuffer = graphics.CreateBuffer(ibDesc);

        const BufferDesc outputDesc = BufferDesc::CreateGenericBufferDesc("RT Output Buffer", sizeof(float) * 3, true);
        outputBuffer = graphics.CreateBuffer(outputDesc);

        ctx.EnqueueDataUpload(triangleVertexBuffer, std::as_bytes(std::span(TriangleVerts)));
        ctx.EnqueueDataUpload(triangleIndexBuffer, std::as_bytes(std::span(TriangleIndices)));
        ctx.Barrier(triangleVertexBuffer, Access::CopyWrite, Access::BuildRead);
        ctx.Barrier(triangleIndexBuffer, Access::CopyWrite, Access::BuildRead);

        ctx.BuildBLAS(triangleBLAS,
                  { .geometry = { BLASGeometryDesc{
                        .vertexBufferBinding = { .buffer = triangleVertexBuffer, .strideByteSize = static_cast<u32>(sizeof(Vertex)), },
                        .indexBufferBinding = IndexBufferBinding{ .buffer = triangleIndexBuffer, .format = IndexFormat::U32, },
                        .transform = std::nullopt,
                        .flags = ASGeometry::Opaque,
                    } } });

        ctx.Barrier(triangleBLAS, Access::BuildWrite, Access::BuildRead | Access::RayTracingRead);

        TLASInstanceDesc instanceDesc{
            .instance = {
                .transform = {
                    1.0f, 0.0f, 0.0f, -0.3f,
                    0.0f, 1.0f, 0.0f, 0.0f,
                    0.0f, 0.0f, 1.0f, 0.0f,
                },
                .instanceID = 0,
            },
            .blas = triangleBLAS,
        };
        ctx.BuildTLAS(triangleTLAS, { .instances = { instanceDesc } });
        ctx.Barrier(triangleTLAS, Access::BuildWrite, Access::RayTracingRead);

        data.tlas = triangleTLAS.GetBindlessRead();
        data.output = outputBuffer.GetBindlessRWStructured<float[3]>();

        graphics.Submit(ctx);
    }

    void TearDown() override
    {
        graphics.DestroyAccelerationStructure(triangleTLAS);
        graphics.DestroyAccelerationStructure(triangleBLAS);
        graphics.DestroyBuffer(triangleVertexBuffer);
        graphics.DestroyBuffer(triangleIndexBuffer);
        graphics.DestroyBuffer(outputBuffer);
        RTVexTest::TearDown();
    }

private:
    static constexpr float DepthValue = 1.0;
    static constexpr float Offset = 0.7f;
    static constexpr std::array TriangleVerts{
        Vertex{ 0, Offset, DepthValue },
        Vertex{ Offset, -Offset, DepthValue },
        Vertex{ -Offset, -Offset, DepthValue },
    };
    static constexpr std::array<u32, 3> TriangleIndices{ 0, 1, 2 };
};

enum RTShaderType
{
    HLSL,
    SLANG,
};

const std::filesystem::path ShaderPath = VexRootPath / "tests/shaders";
static std::filesystem::path GetShaderName(RTShaderType shaderType)
{
    if (shaderType == HLSL)
        return ShaderPath / "RayTracingTest.hlsl";
    else
        return ShaderPath / "RayTracingTest.slang";
}

struct RTShaderTest
    : public RTTestFixture
    , public testing::WithParamInterface<RTShaderType>
{
};

// ---------------------------------------------------------------------------
// Compile / smoke tests
// ---------------------------------------------------------------------------

// Minimum viable pipeline: one of each required shader type.
TEST_P(RTShaderTest, CompilePipeline_SingleRayGen_SingleMiss_SingleHitGroup)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(shaderCompiler.GetRayTracingShaderCollection(
        RayTracingShaderKey{
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

// Two raygens in the collection; dispatch selects index 1 (RayGenBasicMain).
TEST_P(RTShaderTest, CompilePipeline_MultipleRayGen)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(shaderCompiler.GetRayTracingShaderCollection(
        RayTracingShaderKey{
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMain",      .type = ShaderType::RayGenerationShader },
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain",   .type = ShaderType::RayMissShader },
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissShadow", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        // Select RayGenBasicMain (index 1). It only uses miss 0 and hit group 0,
        // both of which are present in the collection above.
        TraceRaysDesc{ .width = 1, .height = 1, .depth = 1, .rayGenShaderIndex = 1 }
    );

    graphics.Submit(ctx);
}

// Two miss shaders in the collection; the raygen (RayGenMain) unconditionally
// fires a shadow ray that references miss index 1 (MissShadow).
TEST_P(RTShaderTest, CompilePipeline_MultipleMissShaders)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain",   .type = ShaderType::RayMissShader },
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissShadow", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
            // RayGenMain calls CallShader(0, ...) so callable 0 must be present.
            .rayCallableShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMain", .type = ShaderType::RayCallableShader },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

// Two hit groups; the raygen (RayGenHitGroupSelectionMain) fires two rays —
// one with RayContributionToHitGroupIndex=0 and one with index=1.
TEST_P(RTShaderTest, CompilePipeline_MultipleHitGroups)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenHitGroupSelectionMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "HitGroup1",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain",    .type = ShaderType::RayClosestHitShader },
                },
                HitGroupKey{
                    .name = "HitGroup2",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMainAlt", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

// Hit group that includes an any-hit shader.
TEST_P(RTShaderTest, CompilePipeline_HitGroup_WithAnyHit)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "HitGroupWithAnyHit",
                    .rayClosestHitShader = ShaderKey{ .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                    .rayAnyHitShader     = ShaderKey{ .filepath = shaderPath, .entryPoint = "AnyHitMain",     .type = ShaderType::RayAnyHitShader     },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

// Pipeline with two callable shaders; RayGenMain calls index 0, RayGenMainAlt calls index 1.
TEST_P(RTShaderTest, CompilePipeline_WithCallableShaders)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    // First dispatch exercises callable 0 (via RayGenMain).
    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain",   .type = ShaderType::RayMissShader },
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissShadow", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
            .rayCallableShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMain",    .type = ShaderType::RayCallableShader },
                ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMainAlt", .type = ShaderType::RayCallableShader },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    ctx.Barrier(outputBuffer, Access::RayTracingWrite, Access::RayTracingWrite);

    // Second dispatch exercises callable 1 (via RayGenMainAlt).
    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMainAlt", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
            .rayCallableShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMain",    .type = ShaderType::RayCallableShader },
                ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMainAlt", .type = ShaderType::RayCallableShader },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

// ---------------------------------------------------------------------------
// SBT selection tests — each explicitly selects a non-default index
// ---------------------------------------------------------------------------

// Two raygens in the SBT; dispatches each one in turn to confirm both work.
TEST_P(RTShaderTest, SBT_SelectDifferentRayGenShaders)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    // RayGenMain needs MissShadow (index 1) and callable 0.
    // RayGenMainAlt needs callable 1.
    // Both are present in every pipeline below.
    const auto collection = shaderCompiler.GetRayTracingShaderCollection({
        .maxPayloadByteSize = 16,
        .maxAttributeByteSize = 8,
        .rayGenerationShaders = {
            ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMain",    .type = ShaderType::RayGenerationShader },
            ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMainAlt", .type = ShaderType::RayGenerationShader },
        },
        .rayMissShaders = {
            ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain",   .type = ShaderType::RayMissShader },
            ShaderKey{ .filepath = shaderPath, .entryPoint = "MissShadow", .type = ShaderType::RayMissShader },
        },
        .hitGroups = {
            HitGroupKey{
                .name = "SimpleHitGroup",
                .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
            },
        },
        .rayCallableShaders = {
            ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMain",    .type = ShaderType::RayCallableShader },
            ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMainAlt", .type = ShaderType::RayCallableShader },
        },
    });

    // Dispatch selecting RayGenMain (index 0).
    ctx.TraceRays(collection,
                  ConstantBinding(data),
                  TraceRaysDesc{ .width = 1, .height = 1, .depth = 1, .rayGenShaderIndex = 0 });

    ctx.Barrier(outputBuffer, Access::RayTracingWrite, Access::RayTracingWrite);

    // Dispatch selecting RayGenMainAlt (index 1).
    ctx.TraceRays(collection,
                  ConstantBinding(data),
                  TraceRaysDesc{ .width = 1, .height = 1, .depth = 1, .rayGenShaderIndex = 1 });

    graphics.Submit(ctx);
}

// RayGenMain fires a shadow ray that always invokes MissShadow at miss index 1
// because the shadow ray direction is orthogonal to the geometry normal and
// misses the triangle.
TEST_P(RTShaderTest, SBT_SelectDifferentMissShaders)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain",   .type = ShaderType::RayMissShader },  // index 0
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissShadow", .type = ShaderType::RayMissShader },  // index 1
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
            // RayGenMain calls CallShader(0, ...) unconditionally.
            .rayCallableShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "CallableMain", .type = ShaderType::RayCallableShader },
            },
        }),
        ConstantBinding(data),
        TraceRaysDesc{ .width = 1, .height = 1, .depth = 1 }
    );

    graphics.Submit(ctx);
}

// RayGenHitGroupSelectionMain fires two rays — one per hit group — so both
// ClosestHitMain and ClosestHitMainAlt are guaranteed to be invoked.
TEST_P(RTShaderTest, SBT_SelectDifferentHitGroups)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenHitGroupSelectionMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "HitGroup1",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain",    .type = ShaderType::RayClosestHitShader },
                },
                HitGroupKey{
                    .name = "HitGroup2",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMainAlt", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        TraceRaysDesc{ .width = 1, .height = 1, .depth = 1 }
    );

    graphics.Submit(ctx);
}

// ---------------------------------------------------------------------------
// Pipeline configuration stress tests
// ---------------------------------------------------------------------------

TEST_P(RTShaderTest, CompilePipeline_VariousRecursionDepths)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    // Depth = 1 (shader internally limits recursion via payload.depth < 3).
    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    ctx.Barrier(outputBuffer, Access::RayTracingWrite, Access::RayTracingWrite);

    // Depth = 5 (pipeline allows deeper recursion; shader self-limits at 3).
    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxRecursionDepth = 5,
            .maxPayloadByteSize = 16,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

TEST_P(RTShaderTest, CompilePipeline_VariousPayloadSizes)
{
    auto ctx = graphics.CreateCommandContext(QueueType::Compute);
    auto shaderPath = GetShaderName(GetParam()).string();

    // Small payload (4 bytes — fits hitValue only).
    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize = 8,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    ctx.Barrier(outputBuffer, Access::RayTracingWrite, Access::RayTracingWrite);

    // Large payload (128 bytes).
    ctx.TraceRays(
        shaderCompiler.GetRayTracingShaderCollection({
            .maxPayloadByteSize  = 128,
            .maxAttributeByteSize = 8,
            .rayGenerationShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "RayGenBasicMain", .type = ShaderType::RayGenerationShader },
            },
            .rayMissShaders = {
                ShaderKey{ .filepath = shaderPath, .entryPoint = "MissMain", .type = ShaderType::RayMissShader },
            },
            .hitGroups = {
                HitGroupKey{
                    .name = "SimpleHitGroup",
                    .rayClosestHitShader = { .filepath = shaderPath, .entryPoint = "ClosestHitMain", .type = ShaderType::RayClosestHitShader },
                },
            },
        }),
        ConstantBinding(data),
        { 1, 1, 1 }
    );

    graphics.Submit(ctx);
}

INSTANTIATE_TEST_SUITE_P(RTShaderTypesTest,
                         RTShaderTest,
                         testing::Values(HLSL, SLANG),
                         [](const ::testing::TestParamInfo<RTShaderType>& info)
                         { return std::string(magic_enum::enum_name(info.param)); });