#include "VexTest.h"

#include <algorithm>

namespace vex
{
struct ClearTest : VexTest
{
};

TEST_F(ClearTest, ClearRenderTargetDefaultAspect)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestRenderTarget",
                                                                TextureFormat::BGRA8_UNORM,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::RenderTarget,
                                                                TextureClearValue{ .color = { 1, 1, 1, 1 } }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture);
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackColorCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Color));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue(readbackColorCtx, std::array<u8, 4>{ 0xFF, 0xFF, 0xFF, 0xFF }));
}

TEST_F(ClearTest, ClearRenderTargetImplicit)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestRenderTarget",
                                                                TextureFormat::BGRA8_UNORM,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::RenderTarget,
                                                                TextureClearValue{ .color = { 1, 1, 1, 1 } }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture, std::nullopt, TextureSubresource{ .aspect = TextureAspect::Color });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackColorCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Color));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue(readbackColorCtx, std::array<u8, 4>{ 0xFF, 0xFF, 0xFF, 0xFF }));
}

TEST_F(ClearTest, ClearRenderTargetExplicit)
{
    auto texture = graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestRenderTarget",
                                                                           TextureFormat::BGRA8_UNORM,
                                                                           10,
                                                                           10,
                                                                           1,
                                                                           TextureUsage::RenderTarget));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture,
                     TextureClearValue{ .color = { 1, 1, 1, 1 } },
                     TextureSubresource{
                         .aspect = TextureAspect::Color,
                     });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackColorCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Color));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue(readbackColorCtx, std::array<u8, 4>{ 0xFF, 0xFF, 0xFF, 0xFF }));
}

TEST_F(ClearTest, ClearDepthOnlyDefaultAspect)
{
    auto texture = graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                           TextureFormat::D32_FLOAT,
                                                                           10,
                                                                           10,
                                                                           1,
                                                                           TextureUsage::DepthStencil,
                                                                           TextureClearValue{ .depth = 0.54f }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture);
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackDepthCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<float>(readbackDepthCtx, 0.54f));
}

TEST_F(ClearTest, ClearDepthOnlyImplicit)
{
    auto texture = graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                           TextureFormat::D32_FLOAT,
                                                                           10,
                                                                           10,
                                                                           1,
                                                                           TextureUsage::DepthStencil,
                                                                           TextureClearValue{ .depth = 0.54f }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture, std::nullopt, TextureSubresource{ .aspect = TextureAspect::Depth });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackDepthCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<float>(readbackDepthCtx, 0.54f));
}

TEST_F(ClearTest, ClearDepthOnlyExpicit)
{
    auto texture = graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                           TextureFormat::D32_FLOAT,
                                                                           10,
                                                                           10,
                                                                           1,
                                                                           TextureUsage::DepthStencil));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture,
                     TextureClearValue{ .depth = 0.54f },
                     TextureSubresource{ .aspect = TextureAspect::Depth });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackDepthCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<float>(readbackDepthCtx, 0.54f));
}

TEST_F(ClearTest, ClearDepthStencilDefaultAspect)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                TextureFormat::D24_UNORM_S8_UINT,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::DepthStencil | TextureUsage::ShaderRead,
                                                                TextureClearValue{ .depth = .54f, .stencil = 0xEE }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture);
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackDepthCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    TextureReadbackContext readbackStencilCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Stencil));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<u32>(readbackDepthCtx, static_cast<u32>(0xFFFFFF * 0.54f)));
    EXPECT_TRUE(ValidateTextureValue<u8>(readbackStencilCtx, 0xEE));
}

TEST_F(ClearTest, ClearDepthStencilImplicit)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                TextureFormat::D24_UNORM_S8_UINT,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::DepthStencil | TextureUsage::ShaderRead,
                                                                TextureClearValue{ .depth = .54f, .stencil = 0xEE }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture,
                     std::nullopt,
                     TextureSubresource{ .aspect = TextureAspect::Stencil | TextureAspect::Depth });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackDepthCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    TextureReadbackContext readbackStencilCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Stencil));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<u32>(readbackDepthCtx, static_cast<u32>(0xFFFFFF * 0.54f)));
    EXPECT_TRUE(ValidateTextureValue<u8>(readbackStencilCtx, 0xEE));
}

TEST_F(ClearTest, ClearDepthStencilExplicit)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                TextureFormat::D24_UNORM_S8_UINT,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::DepthStencil | TextureUsage::ShaderRead));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture,
                     TextureClearValue{ .depth = 1.0f, .stencil = 0xEE },
                     TextureSubresource{ .aspect = TextureAspect::Stencil | TextureAspect::Depth });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackDepthCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Depth));
    TextureReadbackContext readbackStencilCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Stencil));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<u32>(readbackDepthCtx, 0xFFFFFF));
    EXPECT_TRUE(ValidateTextureValue<u8>(readbackStencilCtx, 0xEE));
}

TEST_F(ClearTest, ClearStencilImplicit)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                TextureFormat::D24_UNORM_S8_UINT,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::DepthStencil | TextureUsage::ShaderRead,
                                                                TextureClearValue{
                                                                    .stencil = 0xEE,
                                                                }));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture, std::nullopt, TextureSubresource{ .aspect = TextureAspect::Stencil });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackStencilCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Stencil));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<u8>(readbackStencilCtx, 0xEE));
}

TEST_F(ClearTest, ClearStencilExplicit)
{
    auto texture =
        graphics.CreateTexture(TextureDesc::CreateTexture2DDesc("TestDepthStencil",
                                                                TextureFormat::D24_UNORM_S8_UINT,
                                                                10,
                                                                10,
                                                                1,
                                                                TextureUsage::DepthStencil | TextureUsage::ShaderRead));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.Barrier(texture, Access::Undefined, Access::CopyWrite);
    ctx.ClearTexture(texture,
                     TextureClearValue{ .stencil = 0xEE },
                     TextureSubresource{ .aspect = TextureAspect::Stencil });
    ctx.Barrier(texture, Access::CopyWrite, Access::CopyRead);

    TextureReadbackContext readbackStencilCtx =
        ctx.EnqueueDataReadback(texture, TextureRegion::SingleMip(0, TextureAspect::Stencil));
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateTextureValue<u8>(readbackStencilCtx, 0xEE));
}

TEST_F(ClearTest, ClearBuffer)
{
    auto buffer = graphics.CreateBuffer(BufferDesc::CreateGenericBufferDesc("Test", 32));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.ClearBuffer(buffer, 42u);
    ctx.Barrier(buffer, Access::CopyWrite, Access::CopyRead);

    BufferReadbackContext readbackCtx = ctx.EnqueueDataReadback(buffer);
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateBufferValue<u32>(readbackCtx, 42u));
}

TEST_F(ClearTest, ClearBufferZero)
{
    auto buffer = graphics.CreateBuffer(BufferDesc::CreateGenericBufferDesc("Test", 32));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    // New buffers can already contain zeros.
    ctx.ClearBuffer(buffer, 42u);
    ctx.Barrier(buffer, Access::CopyWrite, Access::CopyWrite);
    ctx.ClearBuffer(buffer);
    ctx.Barrier(buffer, Access::CopyWrite, Access::CopyRead);

    BufferReadbackContext readbackCtx = ctx.EnqueueDataReadback(buffer);
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateBufferValue<u32>(readbackCtx, 0u));
}

TEST_F(ClearTest, ClearBufferWeirdByteSize)
{
    auto buffer = graphics.CreateBuffer(BufferDesc::CreateGenericBufferDesc("Test", 23));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.ClearBuffer(buffer, 1u, BufferRegion{ .byteOffset = 0, .byteSize = 20 });
    ctx.Barrier(buffer, Access::CopyWrite, Access::CopyRead);

    BufferReadbackContext readbackCtx = ctx.EnqueueDataReadback(buffer);
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateBufferValue<u32>(readbackCtx, 1u));
}

TEST_F(ClearTest, ClearBufferOffset)
{
    auto buffer = graphics.CreateBuffer(BufferDesc::CreateGenericBufferDesc("Test", 32));

    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

    ctx.ClearBuffer(buffer, 42u);
    ctx.Barrier(buffer, Access::CopyWrite, Access::CopyWrite);
    ctx.ClearBuffer(buffer, 1u, BufferRegion{ .byteOffset = 16, .byteSize = 16 });
    ctx.Barrier(buffer, Access::CopyWrite, Access::CopyRead);

    BufferReadbackContext readbackCtx = ctx.EnqueueDataReadback(buffer);
    graphics.WaitForTokenOnCPU(graphics.Submit(ctx));

    EXPECT_TRUE(ValidateBufferValue<u32>(readbackCtx, 42u, 0, 4));
    EXPECT_TRUE(ValidateBufferValue<u32>(readbackCtx, 1u, 4, 4));
}

} // namespace vex
