#include "ExamplePaths.h"

#include <Vex.h>

static constexpr vex::u32 N = 10;
static constexpr vex::u32 M = 1024;

int main()
{
    vex::Graphics graphics{ vex::GraphicsCreateDesc{
        .useSwapChain = false,
    } };

    vex::ShaderCompiler shaderCompiler;

    vex::CommandContext ctx = graphics.CreateCommandContext(vex::QueueType::Compute);

    vex::Buffer resultBuffer = graphics.CreateBuffer(
        vex::BufferDesc{ .name = "Result Buffer",
                         .byteSize = sizeof(float) * M,
                         .usage = vex::BufferUsage::ShaderRead | vex::BufferUsage::ShaderReadWrite,
                         .memoryLocality = vex::ResourceMemoryLocality::GPUOnly });

    // Begins a timestamp for the global command context
    vex::QueryHandle globalQueryHandle = ctx.BeginTimestampQuery();
    vex::QueryHandle dispatchQueries[N]{};

    // Obtain the bindless handle of our output resource, which we need for our compute passes.
    vex::BindlessHandle passHandle = resultBuffer.GetBindlessRWStructured<float>();

    for (auto i = 0; i < N; ++i)
    {
        // Begins a timestamp query for iteration i
        dispatchQueries[i] = ctx.BeginTimestampQuery();
        static const vex::ShaderKey ComputeShader{
            .filepath = (ExamplesDir / "hello_benchmark/Dummy.cs.hlsl").string(),
            .entryPoint = "CSMain",
            .type = vex::ShaderType::ComputeShader,
        };
        ctx.Dispatch(shaderCompiler.GetShaderView(ComputeShader),
                     vex::ConstantBinding{ passHandle },
                     std::array{ M / 8, 1u, 1u });

        ctx.EndTimestampQuery(dispatchQueries[i]);

        // The next dispatch depends on the values written by this one (ComputeWrite also includes reading).
        ctx.Barrier(resultBuffer, vex::Access::ComputeWrite, vex::Access::ComputeWrite);
    }
    ctx.EndTimestampQuery(globalQueryHandle);

    vex::SyncToken token = graphics.Submit(ctx);

    graphics.WaitForTokenOnCPU(token);

    vex::Query globalQuery = *graphics.GetTimestampValue(globalQueryHandle);
    for (auto i = 0; i < N; ++i)
    {
        vex::Query dispatchQuery = *graphics.GetTimestampValue(dispatchQueries[i]);
        VEX_LOG(vex::LogLevel::Info, "Dispatch {}: {:.5f}ms", i, dispatchQuery.durationMs);
    }
    VEX_LOG(vex::LogLevel::Info, "Total time: {:.5f}ms", globalQuery.durationMs);
}
