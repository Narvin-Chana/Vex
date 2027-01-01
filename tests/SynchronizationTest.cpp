#include "VexTest.h"

#include <cstddef>
#include <format>
#include <random>
#include <span>
#include <string>
#include <vector>

namespace vex
{

struct SynchronizationTest : public VexTest
{
    // Outside of copies, resources always stay in CopyRead.
    SyncToken InitializeTextures(const std::vector<Texture>& textures)
    {
        CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);
        for (const Texture& texture : textures)
        {
            ctx.Barrier(texture, Access::Undefined, Access::CopyRead);
        }
        return graphics.Submit(ctx);
    }

    template <class ResourceT>
    static void CopyResource(CommandContext& ctx, const ResourceT& source, const ResourceT& destination)
    {
        ctx.Barrier(destination, Access::CopyRead, Access::CopyWrite);
        ctx.Copy(source, destination);
        ctx.Barrier(destination, Access::CopyWrite, Access::CopyRead);
    }
};

TEST_F(SynchronizationTest, GraphicsCreationFlush)
{
    // Simple submit then flush
    CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);
    graphics.Submit(ctx);
    graphics.FlushGPU();
}

TEST_F(SynchronizationTest, ImmediateSubmission)
{
    CommandContext ctx1 = graphics.CreateCommandContext(QueueType::Graphics);
    graphics.Submit(ctx1);
    CommandContext ctx2 = graphics.CreateCommandContext(QueueType::Compute);
    graphics.Submit(ctx2);
    CommandContext ctx3 = graphics.CreateCommandContext(QueueType::Copy);
    graphics.Submit(ctx3);
}

TEST_F(SynchronizationTest, SubmissionOfListOfCommandContexts)
{
    std::vector<CommandContext> ctxs;
    for (int i = 0; i < 32; ++i)
    {
        ctxs.push_back(graphics.CreateCommandContext(QueueType::Graphics));
    }
    graphics.Submit(ctxs);
}

TEST_F(SynchronizationTest, ImmediateSubmissionBatched)
{
    CommandContext ctx1 = graphics.CreateCommandContext(QueueType::Graphics);
    CommandContext ctx2 = graphics.CreateCommandContext(QueueType::Compute);
    CommandContext ctx3 = graphics.CreateCommandContext(QueueType::Copy);
    std::vector<CommandContext> submissions;
    submissions.push_back(std::move(ctx1));
    submissions.push_back(std::move(ctx2));
    submissions.push_back(std::move(ctx3));
    graphics.Submit(submissions);
}

TEST_F(SynchronizationTest, CrossQueueDependecy)
{
    SyncToken tokens;
    SyncToken graphicsTokens;

    // Submit work on compute queue
    {
        CommandContext computeCtx = graphics.CreateCommandContext(QueueType::Compute);
        tokens = graphics.Submit(computeCtx);
        VEX_LOG(Info, "Submitted compute work, token: {}/{}", tokens.queueType, tokens.value);
    }

    // Submit work on graphics queue that depends on compute
    {
        CommandContext graphicsCtx = graphics.CreateCommandContext(QueueType::Graphics);
        graphicsTokens = graphics.Submit(graphicsCtx, { &tokens, 1 });
        VEX_LOG(Info,
                "Submitted graphics work dependent on compute, token: {}/{}",
                graphicsTokens.queueType,
                graphicsTokens.value);
    }

    // Submit copy work that depends on graphics
    {
        CommandContext copyCtx = graphics.CreateCommandContext(QueueType::Copy);
        auto copyTokens = graphics.Submit(copyCtx, { &graphicsTokens, 1 });
        VEX_LOG(Info,
                "Submitted copy work dependent on graphics, token: {}/{}",
                copyTokens.queueType,
                copyTokens.value);
    }
}

TEST_F(SynchronizationTest, HeavyResouceCreationAndUsage)
{
    std::vector<Texture> textures;
    std::vector<Buffer> buffers;
    std::vector<SyncToken> allTokens;

    // Create a bunch of resources
    for (int i = 0; i < 10; ++i)
    {
        TextureDesc texDesc{};
        texDesc.name = std::format("Test3 Tex_{}", i);
        texDesc.width = 512;
        texDesc.height = 512;
        texDesc.format = TextureFormat::RGBA8_UNORM;
        texDesc.usage = TextureUsage::ShaderRead;
        textures.push_back(graphics.CreateTexture(texDesc));

        BufferDesc bufDesc{};
        bufDesc.name = std::format("Test3 Buf_{}", i);
        bufDesc.byteSize = 1024ull * 1024ull; // 1MB
        bufDesc.usage = BufferUsage::ShaderRead;
        bufDesc.memoryLocality = ResourceMemoryLocality::GPUOnly;
        buffers.push_back(graphics.CreateBuffer(bufDesc));

        VEX_LOG(Verbose, "Created texture {} and buffer {}", i, i);
    }

    InitializeTextures(textures);

    // Perform random operations on different queues
    std::mt19937 gen(1234567);
    std::uniform_int_distribution<> queueDis(0, 2);
    std::uniform_int_distribution<> resourceDis(0, 9);

    for (int iteration = 0; iteration < 20; ++iteration)
    {
        QueueType queueType = static_cast<QueueType>(queueDis(gen));
        int srcIdx = resourceDis(gen);
        int dstIdx = resourceDis(gen);

        while (dstIdx == srcIdx)
        {
            dstIdx = resourceDis(gen);
        }

        // Use some dependencies from previous iterations
        std::span<SyncToken> deps =
            allTokens.size() > 3 ? std::span<SyncToken>(allTokens.end() - 3, allTokens.end()) : std::span<SyncToken>();

        CommandContext ctx = graphics.CreateCommandContext(queueType);

        if (queueType == QueueType::Graphics && srcIdx != dstIdx)
        {
            // Graphics operations
            CopyResource(ctx, textures[srcIdx], textures[dstIdx]);
            VEX_LOG(Verbose, "Graphics: Copied texture {} to {}", srcIdx, dstIdx);
        }
        else if (queueType == QueueType::Copy && srcIdx != dstIdx)
        {
            // Copy operations
            CopyResource(ctx, buffers[srcIdx], buffers[dstIdx]);
            VEX_LOG(Verbose, "Copy: Copied buffer {} to {}", srcIdx, dstIdx);
        }

        allTokens.push_back(graphics.Submit(ctx, deps));

        VEX_LOG(Verbose, "Iteration {}: Submitted to {} queue", iteration, queueType);
    }

    // Wait for some random tokens to complete
    for (int i = 0; i < std::min(5, static_cast<int>(allTokens.size())); ++i)
    {
        int tokenIdx = std::uniform_int_distribution<>(0, allTokens.size() - static_cast<std::size_t>(1))(gen);
        VEX_LOG(Info, "Waiting for token {}/{}", allTokens[tokenIdx].queueType, allTokens[tokenIdx].value);
        graphics.WaitForTokenOnCPU(allTokens[tokenIdx]);
        VEX_LOG(Info, "Token completed!");
    }

    // Cleanup
    for (auto& tex : textures)
    {
        graphics.DestroyTexture(tex);
    }
    for (auto& buf : buffers)
    {
        graphics.DestroyBuffer(buf);
    }
}

TEST_F(SynchronizationTest, RapidContextCreationDestruction)
{
    std::vector<SyncToken> tokens;

    for (int i = 0; i < 50; ++i)
    {
        QueueType queueType = static_cast<QueueType>(i % 3);

        // Randomly use dependencies
        std::span<SyncToken> deps;
        if (!tokens.empty() && (i % 3 == 0))
        {
            deps = std::span(tokens.end() - 1, tokens.end());
        }

        {
            CommandContext ctx = graphics.CreateCommandContext(queueType);
            tokens.push_back(graphics.Submit(ctx, deps));
        }

        // Occasionally flush GPU
        if (i % 10 == 0)
        {
            VEX_LOG(Verbose, "Flushing GPU at iteration {}", i);
            graphics.FlushGPU();
        }
    }
}

TEST_F(SynchronizationTest, SubmissionWithDependency)
{
    std::vector<SyncToken> immediateTokens;

    // Create some immediate work
    {
        CommandContext ctx1 = graphics.CreateCommandContext(QueueType::Compute);
        immediateTokens.push_back(graphics.Submit(ctx1));
    }

    // Create work that depends on immediate work
    {
        CommandContext ctx2 = graphics.CreateCommandContext(QueueType::Graphics);
        graphics.Submit(ctx2, immediateTokens);
    }

    // Create more immediate work
    {
        CommandContext ctx3 = graphics.CreateCommandContext(QueueType::Copy);
        auto moreTokens = graphics.Submit(ctx3);
        immediateTokens.push_back(moreTokens);
    }

    // Wait for first and third immediate work
    for (const auto& token : immediateTokens)
    {
        graphics.WaitForTokenOnCPU(token);
    }
}

TEST_F(SynchronizationTest, ResourceUploadTorture)
{
    // Create upload buffer
    BufferDesc uploadBufDesc{};
    uploadBufDesc.name = "Test6 Buf";
    uploadBufDesc.byteSize = 1024 * 1024; // 1MB
    uploadBufDesc.usage = BufferUsage::None;
    uploadBufDesc.memoryLocality = ResourceMemoryLocality::CPUWrite;
    auto uploadBuffer = graphics.CreateBuffer(uploadBufDesc);

    // Create target texture
    TextureDesc texDesc{};
    texDesc.name = "Test6 Tex";
    texDesc.width = 256;
    texDesc.height = 256;
    texDesc.format = TextureFormat::RGBA8_UNORM;
    texDesc.usage = TextureUsage::ShaderRead | TextureUsage::RenderTarget;
    auto targetTexture = graphics.CreateTexture(texDesc);

    std::vector<SyncToken> uploadTokens;

    // Perform multiple uploads
    for (int i = 0; i < 10; ++i)
    {
        std::span<SyncToken> deps = uploadTokens.size() > 2
                                        ? std::span<SyncToken>(uploadTokens.end() - 2, uploadTokens.end())
                                        : std::span<SyncToken>();

        // Textures cannot be transitioned on a copy queue.
        CommandContext ctx = graphics.CreateCommandContext(QueueType::Graphics);

        // Generate dummy data and upload a 1024 section of the buffer.
        std::vector<byte> dummyData(1024, static_cast<byte>(i));
        ctx.EnqueueDataUpload(uploadBuffer, dummyData, BufferRegion{ .byteOffset = 1024ull * i, .byteSize = 1024 });
        ctx.Barrier(targetTexture, Access::Undefined, Access::CopyWrite);
        ctx.Copy(uploadBuffer, targetTexture);

        uploadTokens.push_back(graphics.Submit(ctx, deps));

        VEX_LOG(Verbose, "Upload iteration {}", i);
    }

    // Wait for all uploads
    for (const auto& token : uploadTokens)
    {
        graphics.WaitForTokenOnCPU(token);
    }

    // Cleanup
    graphics.DestroyBuffer(uploadBuffer);
    graphics.DestroyTexture(targetTexture);
}

TEST_F(SynchronizationTest, FinalStressTest)
{
    std::vector<SyncToken> allTokens;
    std::vector<Texture> textures;
    std::vector<Buffer> buffers;

    // Create resources
    for (int i = 0; i < 5; ++i)
    {
        TextureDesc texDesc{};
        texDesc.name = std::format("Test7 Tex_{}", i);
        texDesc.width = 128;
        texDesc.height = 128;
        texDesc.format = TextureFormat::RGBA8_UNORM;
        texDesc.usage = TextureUsage::ShaderRead;
        textures.push_back(graphics.CreateTexture(texDesc));

        BufferDesc bufDesc{};
        bufDesc.name = std::format("Test7 Buf_{}", i);
        bufDesc.byteSize = 64ull * 1024ull;
        bufDesc.usage = BufferUsage::ShaderRead;
        bufDesc.memoryLocality = ResourceMemoryLocality::GPUOnly;
        buffers.push_back(graphics.CreateBuffer(bufDesc));
    }

    allTokens.push_back(InitializeTextures(textures));

    // Chaotic submission pattern
    std::mt19937 gen(123498351);

    for (int i = 0; i < 30; ++i)
    {
        // All queues use the same resources, so each submission has to wait on the previous one.
        std::vector<SyncToken> deps{ allTokens.back() };
        // Random dependencies
        if (allTokens.size() > 5)
        {
            int startIdx = std::uniform_int_distribution<>(0, allTokens.size() - 3)(gen);
            deps.insert(deps.end(), allTokens.begin() + startIdx, allTokens.begin() + startIdx + 2);
        }

        {
            QueueType queueType = static_cast<QueueType>(i % 3);
            CommandContext ctx = graphics.CreateCommandContext(queueType);

            // Random operations
            int opType = i % 4;
            if (opType == 0 && queueType != QueueType::Copy)
            {
                // Texture copy
                int src = i % textures.size();
                int dst = (i + 1) % textures.size();
                if (src != dst)
                {
                    CopyResource(ctx, textures[src], textures[dst]);
                }
            }
            else if (opType == 1)
            {
                // Buffer copy
                int src = i % buffers.size();
                int dst = (i + 1) % buffers.size();
                if (src != dst)
                {
                    CopyResource(ctx, buffers[src], buffers[dst]);
                }
            }

            allTokens.push_back(graphics.Submit(ctx, deps));
        }

        // Random flushes
        if (i % 7 == 0)
        {
            graphics.FlushGPU();
            VEX_LOG(Verbose, "Random flush at iteration {}", i);
        }

        // Random waits
        if (!allTokens.empty() && i % 5 == 0)
        {
            int tokenIdx = std::uniform_int_distribution<>(0, allTokens.size() - 1)(gen);
            graphics.WaitForTokenOnCPU(allTokens[tokenIdx]);
        }
    }

    // Cleanup
    for (auto& tex : textures)
    {
        graphics.DestroyTexture(tex);
    }
    for (auto& buf : buffers)
    {
        graphics.DestroyBuffer(buf);
    }
}

} // namespace vex