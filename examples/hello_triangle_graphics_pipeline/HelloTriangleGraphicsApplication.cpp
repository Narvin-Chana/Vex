#include "HelloTriangleGraphicsApplication.h"

#include <span>

#include <GLFWIncludes.h>

HelloTriangleGraphicsApplication::HelloTriangleGraphicsApplication()
    : ExampleApplication("HelloTriangleGraphicsApplication")
{
    graphics = std::make_unique<vex::Graphics>(vex::GraphicsCreateDesc{
        .platformWindow = { .windowHandle = GetPlatformWindowHandle(), .width = DefaultWidth, .height = DefaultHeight },
        .useSwapChain = true,
        .enableGPUDebugLayer = !VEX_SHIPPING,
        .enableGPUBasedValidation = !VEX_SHIPPING });

    // Example of CPU accessible buffer
    colorBuffer = graphics->CreateBuffer({ .name = "Color Buffer",
                                           .byteSize = sizeof(float) * 4,
                                           .usage = vex::BufferUsage::ShaderReadUniform,
                                           .memoryLocality = vex::ResourceMemoryLocality::GPUOnly });

    // Working texture we'll fill in then copy to the backbuffer.
    workingTexture =
        graphics->CreateTexture({ .name = "Working Texture",
                                  .type = vex::TextureType::Texture2D,
                                  .format = vex::TextureFormat::RGBA8_UNORM,
                                  .width = DefaultWidth,
                                  .height = DefaultHeight,
                                  .depthOrSliceCount = 1,
                                  .mips = 1,
                                  .usage = vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite });
}

void HelloTriangleGraphicsApplication::Run()
{
    while (!glfwWindowShouldClose(window))
    {
        PollEvents();

        // Command context is used to record commands to be executed by the GPU.
        vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);
        {
            VEX_GPU_SCOPED_EVENT_COL(ctx, "Triangles", 1, 0, 1);

            // Make the color buffer's contents oscillate over time.
            const double currentTime = glfwGetTime();
            float oscillatedColor = static_cast<float>(cos(currentTime) / 2 + 0.5);
            float invOscillatedColor = 1 - oscillatedColor;
            float color[4] = { invOscillatedColor, oscillatedColor, invOscillatedColor, 1.0 };

            // Upload the constant data to our color buffer.
            // The previous frame could still be reading the buffer on the GPU.
            ctx.Barrier(colorBuffer, vex::Access::PixelRead, vex::Access::CopyWrite);
            ctx.EnqueueDataUpload(colorBuffer, std::as_bytes(std::span(color)));
            ctx.Barrier(colorBuffer, vex::Access::CopyWrite, vex::Access::PixelRead);

            ctx.SetScissor(0, 0, width, height);

            // Setup our draw call's description.
            vex::DrawDesc hlslDrawDesc{
                .vertexShader = shaderCompiler.GetShaderView({
                    .filepath = (ExamplesDir / "hello_triangle_graphics_pipeline" / "HelloTriangleGraphicsShader.hlsl")
                                    .string(),
                    .entryPoint = "VSMain",
                    .type = vex::ShaderType::VertexShader,
                }),
                .pixelShader = shaderCompiler.GetShaderView({
                    .filepath = (ExamplesDir / "hello_triangle_graphics_pipeline" / "HelloTriangleGraphicsShader.hlsl")
                                    .string(),
                    .entryPoint = "PSMain",
                    .type = vex::ShaderType::PixelShader,
                }),
            };

            vex::DrawDesc slangDrawDesc{
                .vertexShader = shaderCompiler.GetShaderView({
                    .filepath = (ExamplesDir / "hello_triangle_graphics_pipeline" / "HelloTriangleGraphicsShader.slang")
                                    .string(),
                    .entryPoint = "VSMain",
                    .type = vex::ShaderType::VertexShader,
                }),
                .pixelShader = shaderCompiler.GetShaderView({
                    .filepath = (ExamplesDir / "hello_triangle_graphics_pipeline" / "HelloTriangleGraphicsShader.slang")
                                    .string(),
                    .entryPoint = "PSMain",
                    .type = vex::ShaderType::PixelShader,
                }),
            };

            // Setup our rendering pass, which clears the present texture.
            const vex::Texture presentTexture = graphics->GetCurrentPresentTexture();
            std::array renderTargets = { vex::RenderTargetBinding{
                .texture = presentTexture,
                .loadOp = vex::LoadOp::Clear,
                .clearValue = vex::TextureClearValue{ .color = { 1, 0.5f, 1, 1 } },
            } };

            // Cursed float overflow UB greatness.
            static float time = 0;
            time += static_cast<float>(currentTime / 1000.0);

            struct LocalConstants
            {
                vex::BindlessHandle colorBufferHandle;
                float time;
            };

            LocalConstants lc{
                .colorBufferHandle = colorBuffer.GetBindlessUniform(),
                .time = time,
            };

            // The previous content is cleared, so it can be discarded.
            ctx.Barrier(presentTexture, vex::Access::Undefined, vex::Access::ColorTarget);
            ctx.BeginRendering({ .renderTargets = renderTargets });
            ctx.SetViewport(0, 0, width / 2.0f, height);
            ctx.Draw(hlslDrawDesc, vex::ConstantBinding(lc), 3);
            ctx.SetViewport(width / 2.0f, 0, width / 2.0f, height);
            ctx.Draw(slangDrawDesc, vex::ConstantBinding(lc), 3);
            ctx.EndRendering();
            ctx.Barrier(presentTexture, vex::Access::ColorTarget, vex::Access::Present);
        }
        graphics->Submit(ctx);

        graphics->Present();
    }
}

void HelloTriangleGraphicsApplication::OnResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        return;
    }

    graphics->DestroyTexture(workingTexture);

    ExampleApplication::OnResize(width, height);

    workingTexture =
        graphics->CreateTexture({ .name = "Working Texture",
                                  .type = vex::TextureType::Texture2D,
                                  .format = vex::TextureFormat::RGBA8_UNORM,
                                  .width = static_cast<uint32_t>(width),
                                  .height = static_cast<uint32_t>(height),
                                  .depthOrSliceCount = 1,
                                  .mips = 1,
                                  .usage = vex::TextureUsage::ShaderRead | vex::TextureUsage::ShaderReadWrite });
}

int main()
{
    HelloTriangleGraphicsApplication application;
    application.Run();
}