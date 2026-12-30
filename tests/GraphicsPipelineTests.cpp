#include "VexTest.h"

using namespace vex;

struct GraphicsPipelineTests : VexTest
{
};

TEST_F(GraphicsPipelineTests, DepthOnlyDraw)
{
    auto texture = graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                           TextureFormat::D24_UNORM_S8_UINT,
                                                                           10,
                                                                           10,
                                                                           1,
                                                                           TextureUsage::DepthStencil));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    DrawDesc desc{
        .vertexShader = shaderCompiler.GetShaderView(ShaderKey{
            .filepath = (TestShaderPath / "GraphicsPipeline.hlsl").string(),
            .entryPoint = "VSMain",
            .type = ShaderType::VertexShader
        }),
        .depthStencilState = {
            .depthTestEnabled = true,
            .depthWriteEnabled = true,
        },
    };

    DepthStencilBinding dsBinding{ .texture = texture };
    RenderingDesc renderingDesc{ .depthStencil = &dsBinding };

    ctx.SetScissor(0, 0, 10, 10);
    ctx.SetViewport(0, 0, 10, 10);
    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture, TextureClearValue{ .depth = 1 });
    ctx.Barrier(texture, Access::CopyWrite, Access::DepthWrite);
    ctx.BeginRendering(renderingDesc);
    ctx.Draw(desc, {}, 3);
    ctx.EndRendering();
    ctx.Barrier(texture, Access::DepthWrite, Access::CopyRead);

    TextureReadbackContext readbackColorCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(!ValidateTextureValue(readbackColorCtx, std::array<u8, 4>{ 1, 1, 1, 1 }));
}