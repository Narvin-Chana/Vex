#include "HelloCube.h"

#include <span>

#include <GLFWIncludes.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

struct Vertex
{
    float position[3];
    float uv[2];
};

static constexpr vex::u32 VertexCount = 8;
static constexpr vex::u32 IndexCount = 36;

static const vex::ShaderKey HLSLVertexShaderKey{
    .filepath = (ExamplesDir / "hello_cube" / "HelloCubeShader.hlsl").string(),
    .entryPoint = "VSMain",
    .type = vex::ShaderType::VertexShader,
};
static const vex::ShaderKey HLSLPixelShaderKey{
    .filepath = (ExamplesDir / "hello_cube" / "HelloCubeShader.hlsl").string(),
    .entryPoint = "PSMain",
    .type = vex::ShaderType::PixelShader,
};
static const vex::ShaderKey SlangVertexShaderKey{
    .filepath = (ExamplesDir / "hello_cube" / "HelloCubeShader.slang").string(),
    .entryPoint = "VSMain",
    .type = vex::ShaderType::VertexShader,
};
static const vex::ShaderKey SlangPixelShaderKey{
    .filepath = (ExamplesDir / "hello_cube" / "HelloCubeShader.slang").string(),
    .entryPoint = "PSMain",
    .type = vex::ShaderType::PixelShader,
};

HelloCubeApplication::HelloCubeApplication()
    : ExampleApplication("HelloCubeApplication")
{
    graphics = std::make_unique<vex::Graphics>(vex::GraphicsCreateDesc{
        .platformWindow = { .windowHandle = GetPlatformWindowHandle(), .width = DefaultWidth, .height = DefaultHeight },
        .useSwapChain = true,
        .staticSamplers = { vex::StaticTextureSampler::CreateSampler(vex::FilterMode::Linear,
                                                                     vex::AddressMode::Clamp) },
    });

    // Depth texture
    depthTexture = graphics->CreateTexture({
        .name = "Depth Texture",
        .type = vex::TextureType::Texture2D,
        .format = vex::TextureFormat::D32_FLOAT,
        .width = static_cast<vex::u32>(width),
        .height = static_cast<vex::u32>(height),
        .usage = vex::TextureUsage::DepthStencil,
        .clearValue = vex::TextureClearValue{ .depth = 0 },
    });

    // Vertex buffer
    vertexBuffer =
        graphics->CreateBuffer(vex::BufferDesc::CreateVertexBufferDesc("Vertex Buffer", sizeof(Vertex) * VertexCount));
    // Index buffer
    indexBuffer =
        graphics->CreateBuffer(vex::BufferDesc::CreateIndexBufferDesc("Index Buffer", sizeof(vex::u32) * IndexCount));

    {
        vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);

        // clang-format off

        // Cube vertices (8 vertices for a cube)
        std::array cubeVertices{
            // Front face
            Vertex{ -0.5f, -0.5f, 0.5f, 0, 0 }, // 0: bottom-left
            Vertex{  0.5f, -0.5f, 0.5f, 1, 0 }, // 1: bottom-right
            Vertex{  0.5f,  0.5f, 0.5f, 1, 1 }, // 2: top-right
            Vertex{ -0.5f,  0.5f, 0.5f, 0, 1 }, // 3: top-left
            // Back face
            Vertex{ -0.5f, -0.5f, -0.5f, 1, 0 }, // 4: bottom-left
            Vertex{  0.5f, -0.5f, -0.5f, 0, 0 }, // 5: bottom-right
            Vertex{  0.5f,  0.5f, -0.5f, 0, 1 }, // 6: top-right
            Vertex{ -0.5f,  0.5f, -0.5f, 1, 1 }, // 7: top-left
        };
    
        // Cube indices (36 indices for 12 triangles, 2 triangles per face)
        std::array<vex::u32, IndexCount> cubeIndices{
            // Front face
            0, 1, 2,    2, 3, 0,
            // Back face  
            4, 6, 5,    6, 4, 7,
            // Left face
            4, 0, 3,    3, 7, 4,
            // Right face
            1, 5, 6,    6, 2, 1,
            // Top face
            3, 2, 6,    6, 7, 3,
            // Bottom face
            4, 5, 1,    1, 0, 4
        };

        // clang-format on

        ctx.EnqueueDataUpload(vertexBuffer, std::as_bytes(std::span(cubeVertices)));
        ctx.EnqueueDataUpload(indexBuffer, std::as_bytes(std::span(cubeIndices)));
        // Vertices are read by the vertex shader, while indices are read by the input assembler.
        ctx.Barrier(vertexBuffer, vex::Access::CopyWrite, vex::Access::VertexRead);
        ctx.Barrier(indexBuffer, vex::Access::CopyWrite, vex::Access::IndexRead);

        // Use the loaded image for mip index 0.
        const std::filesystem::path uvImagePath = ExamplesDir / "uv-guide.png";
        vex::i32 width, height, channels;
        vex::u8* imageData = stbi_load(uvImagePath.string().c_str(), &width, &height, &channels, 4);
        if (!imageData)
        {
            const char* error = stbi_failure_reason();
            VEX_LOG(vex::Fatal, "Failed to load uv-guide.png: {}", error);
        }

        // Vex requires that the upload data for textures be tightly packed together! This shouldn't be an issue as most
        // file formats tightly pack data to avoid wasting space with padding.
        std::vector<vex::u8> fullImageData;
        fullImageData.reserve(width * height * channels);
        std::copy_n(imageData, width * height * channels, std::back_inserter(fullImageData));

        uvGuideTexture =
            graphics->CreateTexture({ .name = "UV Guide",
                                      .type = vex::TextureType::Texture2D,
                                      .format = vex::TextureFormat::RGBA8_UNORM,
                                      .width = static_cast<vex::u32>(width),
                                      .height = static_cast<vex::u32>(height),
                                      .depthOrSliceCount = 1,
                                      .mips = 0, // 0 means max mips (down to 1x1)
                                      .usage = vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite });

        // Transition all mips, even though only the first one is uploaded to, in order to keep them in the same access.
        ctx.Barrier(uvGuideTexture, vex::Access::Undefined, vex::Access::CopyWrite);
        // Upload only to the first mip
        ctx.EnqueueDataUpload(
            uvGuideTexture,
            std::as_bytes(std::span(fullImageData.begin(), fullImageData.begin() + width * height * channels)),
            vex::TextureRegion::SingleMip(0));
        ctx.Barrier(uvGuideTexture, vex::Access::CopyWrite, vex::Access::PixelRead);

        graphics->Submit(ctx);

        stbi_image_free(imageData);
    }
}

void HelloCubeApplication::Run()
{
    while (!glfwWindowShouldClose(window))
    {
        PollEvents();
        {
            // Make the cube spin over time.
            const double currentTime = glfwGetTime();

            vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);

            // Fill in all mips using the first one, the underlying texture is encoded in SRGB so be sure to do an
            // SRGB-aware downscale!
            // GenerateMips expects all mips in ComputeRead, and leaves them in it.
            ctx.Barrier(uvGuideTexture, vex::Access::PixelRead, vex::Access::ComputeRead);
            ctx.GenerateMips({ .texture = uvGuideTexture, .isSRGB = true });
            ctx.Barrier(uvGuideTexture, vex::Access::ComputeRead, vex::Access::PixelRead);

            ctx.SetScissor(0, 0, width, height);
            ctx.SetViewport(0, 0, static_cast<float>(width), static_cast<float>(height));

            vex::DepthStencilState depthStencilState{
                .depthTestEnabled = true,
                .depthWriteEnabled = true,
                .depthCompareOp = vex::CompareOp::GreaterEqual,
            };

            // Setup our draw call's description...
            vex::DrawDesc hlslDrawDesc{
                .vertexShader = shaderCompiler.GetShaderView(HLSLVertexShaderKey),
                .pixelShader = shaderCompiler.GetShaderView(HLSLPixelShaderKey),
                .depthStencilState = depthStencilState,
            };

            vex::DrawDesc slangDrawDesc{
                .vertexShader = shaderCompiler.GetShaderView(SlangVertexShaderKey),
                .pixelShader = shaderCompiler.GetShaderView(SlangPixelShaderKey),
                .depthStencilState = depthStencilState,
            };

            // ...and resources.
            vex::IndexBufferBinding indexBufferBinding{
                .buffer = indexBuffer,
                .format = vex::IndexFormat::U32,
            };
            // Setup our rendering pass, which clears the present and depth textures.
            const vex::Texture presentTexture = graphics->GetCurrentPresentTexture();
            std::array renderTargets = { vex::RenderTargetBinding{
                .texture = presentTexture,
                .loadOp = vex::LoadOp::Clear,
                .clearValue = vex::TextureClearValue{ .color = { 0.2f, 0.2f, 0.2f, 1 } },
            } };
            vex::DepthStencilBinding depthStencilBinding{
                .texture = depthTexture,
                .depthLoadOp = vex::LoadOp::Clear,
            };

            vex::BindlessHandle vertexBufferHandle = vertexBuffer.GetBindlessStructured<Vertex>();
            vex::BindlessHandle uvGuideHandle = uvGuideTexture.GetBindlessRead();

            struct UniformData
            {
                vex::BindlessHandle vertexBufferHandle;
                float currentTime{};
                vex::BindlessHandle uvGuideHandle;
            };
            UniformData data{
                .vertexBufferHandle = vertexBufferHandle,
                .currentTime = static_cast<float>(currentTime),
                .uvGuideHandle = uvGuideHandle,
            };
            // Both targets are cleared, so their previous content can be discarded.
            ctx.Barrier(presentTexture, vex::Access::Undefined, vex::Access::ColorTarget);
            ctx.Barrier(depthTexture, vex::Access::Undefined, vex::Access::DepthWrite);
            ctx.BeginRendering({ .renderTargets = renderTargets, .depthStencil = &depthStencilBinding });
            {
                VEX_GPU_SCOPED_EVENT(ctx, "HLSL Cube");
                ctx.DrawIndexed(hlslDrawDesc, indexBufferBinding, vex::ConstantBinding(data), IndexCount);
            }
            {
                VEX_GPU_SCOPED_EVENT(ctx, "Slang Cube");
                ctx.DrawIndexed(slangDrawDesc, indexBufferBinding, vex::ConstantBinding(data), IndexCount);
            }
            ctx.EndRendering();
            ctx.Barrier(presentTexture, vex::Access::ColorTarget, vex::Access::Present);
            graphics->Submit(ctx);
        }
        graphics->Present();
    }
}

void HelloCubeApplication::OnResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        return;
    }

    graphics->DestroyTexture(depthTexture);

    ExampleApplication::OnResize(width, height);

    depthTexture = graphics->CreateTexture({
        .name = "Depth Texture",
        .type = vex::TextureType::Texture2D,
        .format = vex::TextureFormat::D32_FLOAT,
        .width = static_cast<vex::u32>(width),
        .height = static_cast<vex::u32>(height),
        .usage = vex::TextureUsage::DepthStencil,
        .clearValue = vex::TextureClearValue{ .depth = 0 },
    });
}

int main()
{
    HelloCubeApplication application;
    application.Run();
}