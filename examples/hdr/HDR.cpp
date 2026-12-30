#include "HDR.h"

#include <span>
#include <utility>

#include <GLFWIncludes.h>

#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

#include <Vex/Core/Utility/MagicEnum.h>

float* hdrData;
vex::i32 hdrWidth, hdrHeight, hdrChannels;

static constexpr vex::u32 FloatRGBANumChannels = 4;

HDRApplication::HDRApplication()
    : ExampleApplication("HDRApplication", hdrWidth * 1.5f, hdrHeight * 1.5f, false)
{
    graphics = std::make_unique<vex::Graphics>(vex::GraphicsCreateDesc{
        .platformWindow = { .windowHandle = GetPlatformWindowHandle(),
                            .width = static_cast<vex::u32>(width),
                            .height = static_cast<vex::u32>(height) },
        .useSwapChain = true,
        .swapChainDesc = { .useHDRIfSupported = true, .preferredColorSpace = preferredColorSpace },
        .enableGPUDebugLayer = !VEX_SHIPPING,
        .enableGPUBasedValidation = !VEX_SHIPPING });

    hdrTexture = graphics->CreateTexture(vex::TextureDesc::CreateTexture2DDesc("Memorial.png",
                                                                               vex::TextureFormat::RGBA32_FLOAT,
                                                                               hdrWidth,
                                                                               hdrHeight,
                                                                               1,
                                                                               vex::TextureUsage::ShaderRead));

    // Upload the HDR image to the GPU.
    vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);

    // New textures are undefined and have to be transitioned before their first use.
    ctx.Barrier(hdrTexture, vex::Access::Undefined, vex::Access::CopyWrite);
    ctx.EnqueueDataUpload(hdrTexture,
                          std::span<const vex::byte>{ reinterpret_cast<vex::byte*>(hdrData),
                                                      hdrWidth * hdrHeight * FloatRGBANumChannels * sizeof(float) });
    ctx.Barrier(hdrTexture, vex::Access::CopyWrite, vex::Access::PixelRead);

    graphics->Submit(ctx);
}

void HDRApplication::Run()
{
    while (!glfwWindowShouldClose(window))
    {
        PollEvents();

        {
            vex::u32 texWidth = hdrTexture.GetDesc().width * 0.75f;
            vex::u32 texHeight = hdrTexture.GetDesc().height * 0.75f;

            vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);

            const vex::Texture presentTexture = graphics->GetCurrentPresentTexture();
            vex::RenderTargetBinding renderTarget = { .texture = presentTexture,
                                                      .isSRGB = false,
                                                      .loadOp = vex::LoadOp::Clear };

            ctx.SetScissor(0, 0, width, height);
            ctx.SetViewport(0, 0, texWidth, texHeight);

            vex::ShaderKey hdrVertexShader{
                .filepath = (ExamplesDir / "hdr" / "HDR.hlsl").string(),
                .entryPoint = "FullscreenTriangleVS",
                .type = vex::ShaderType::VertexShader,
            };
            vex::ShaderKey hdrPixelShader{
                .filepath = (ExamplesDir / "hdr" / "HDR.hlsl").string(),
                .entryPoint = "TonemapPS",
                .type = vex::ShaderType::PixelShader,
            };
            hdrPixelShader.defines.emplace_back(
                "COLOR_SPACE",
                std::to_string(std::to_underlying(graphics->GetCurrentHDRColorSpace()) + 1));

            vex::DrawDesc drawDesc;
            drawDesc.vertexShader = shaderCompiler.GetShaderView(hdrVertexShader);
            drawDesc.pixelShader = shaderCompiler.GetShaderView(hdrPixelShader);

            struct PassConstants
            {
                vex::BindlessHandle linearSamplerHandle;
                vex::BindlessHandle hdrTextureHandle;
            } data{
                .linearSamplerHandle = graphics->GetBindlessSampler(
                    vex::BindlessTextureSampler::CreateSampler(vex::FilterMode::Linear, vex::AddressMode::Clamp)),
                .hdrTextureHandle = hdrTexture.GetBindlessRead(),
            };

            // The previous content is cleared, so it can be discarded (barriers cannot be emitted inside a Begin/End
            // Rendering scope).
            ctx.Barrier(presentTexture, vex::Access::Undefined, vex::Access::ColorTarget);
            ctx.BeginRendering({ .renderTargets = { &renderTarget, 1 } });

            ctx.Draw(drawDesc, vex::ConstantBinding{ data }, 3);

            ctx.SetViewport(texWidth, 0, texWidth, texHeight);
            ctx.Draw(drawDesc, vex::ConstantBinding{ data }, 3);

            hdrVertexShader.filepath = (ExamplesDir / "hdr" / "HDR.slang").string();
            hdrPixelShader.filepath = (ExamplesDir / "hdr" / "HDR.slang").string();
            hdrPixelShader.defines = {};

            drawDesc.vertexShader = shaderCompiler.GetShaderView(hdrVertexShader);
            drawDesc.pixelShader = shaderCompiler.GetShaderView(hdrPixelShader);

            ctx.SetViewport(0, texHeight, texWidth, texHeight);
            ctx.Draw(drawDesc, vex::ConstantBinding{ data }, 3);

            hdrPixelShader.defines.emplace_back(
                "COLOR_SPACE",
                std::to_string(std::to_underlying(graphics->GetCurrentHDRColorSpace()) + 1));
            drawDesc.pixelShader = shaderCompiler.GetShaderView(hdrPixelShader);

            ctx.SetViewport(texWidth, texHeight, texWidth, texHeight);
            ctx.Draw(drawDesc, vex::ConstantBinding{ data }, 3);

            ctx.EndRendering();
            ctx.Barrier(presentTexture, vex::Access::ColorTarget, vex::Access::Present);

            graphics->Submit(ctx);
        }

        graphics->Present();

        if (logSwapChainColorSpace)
        {
            if (graphics->GetCurrentHDRColorSpace() == graphics->GetPreferredHDRColorSpace())
            {
                VEX_LOG(vex::Info, "Color space successfully changed to {}.", graphics->GetCurrentHDRColorSpace());
            }
            else
            {
                VEX_LOG(vex::Info,
                        "Color space change failed due to being unsupported. Preferred: {}, Actual: {}.",
                        graphics->GetPreferredHDRColorSpace(),
                        graphics->GetCurrentHDRColorSpace());
            }
            logSwapChainColorSpace = false;
        }
    }
}

void HDRApplication::HandleKeyInput(int key, int scancode, int action, int mods)
{
    if (graphics && action == GLFW_PRESS && key == GLFW_KEY_SPACE)
    {
        vex::ColorSpace newColorSpace =
            static_cast<vex::ColorSpace>((std::to_underlying(graphics->GetPreferredHDRColorSpace()) + 1) %
                                         magic_enum::enum_count<vex::ColorSpace>());
        // Changing the preferred color space will only actually happen upon the next present.
        graphics->SetPreferredHDRColorSpace(newColorSpace);
        // Since the preferred color space might not actually be applied, we will look at the state of the swapchain
        // colorspace after the next present.
        logSwapChainColorSpace = true;
    }
    ExampleApplication::HandleKeyInput(key, scancode, action, mods);
}

void HDRApplication::OnResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        return;
    }

    ExampleApplication::OnResize(width, height);
}

int main()
{
    // Read the HDR image from the filesystem with stb_image.
    std::filesystem::path hdrImagePath = ExamplesDir / "memorial.hdr";

    // stbi returns the number of channels of actual data, we're interested in the total number of channels including
    // padding for upload purposes.
    hdrData = stbi_loadf(hdrImagePath.string().c_str(), &hdrWidth, &hdrHeight, &hdrChannels, FloatRGBANumChannels);
    if (!hdrData)
    {
        const char* error = stbi_failure_reason();
        VEX_LOG(vex::Fatal, "Failed to load HDR: {}", error);
    }

    HDRApplication hdr;
    hdr.Run();

    stbi_image_free(hdrData);
}