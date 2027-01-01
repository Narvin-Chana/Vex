#include "RenderDocApplication.h"

#include <GLFWIncludes.h>
#include <VexRenderDoc.h>

RenderDocApplication::RenderDocApplication()
    : ExampleApplication("RenderDocApplication")
{
    // Graphics debuggers have to be initialized before graphics device creation.
    RenderDoc::Setup();

    graphics = std::make_unique<vex::Graphics>(vex::GraphicsCreateDesc{
        .platformWindow = { .windowHandle = GetPlatformWindowHandle(), .width = DefaultWidth, .height = DefaultHeight },
        .enableGPUDebugLayer = !VEX_SHIPPING,
        .enableGPUBasedValidation = !VEX_SHIPPING });
}

RenderDocApplication::~RenderDocApplication()
{
    RenderDoc::Teardown();
}

void RenderDocApplication::Run()
{
    static bool hasCaptured = false;

    while (!glfwWindowShouldClose(window))
    {
        PollEvents();

        if (!hasCaptured)
        {
            RenderDoc::StartCapture();

            RenderDoc::EndCapture();
            VEX_LOG(vex::Info, "Capture frame with RenderDoc");
            hasCaptured = true;
        }

        // Present expects the texture to be in the Present access, even when there is nothing to draw.
        const vex::Texture presentTexture = graphics->GetCurrentPresentTexture();
        vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);
        ctx.Barrier(presentTexture, vex::Access::Undefined, vex::Access::CopyWrite);
        ctx.ClearTexture(presentTexture);
        ctx.Barrier(presentTexture, vex::Access::CopyWrite, vex::Access::Present);
        graphics->Submit(ctx);

        graphics->Present();
    }
}

void RenderDocApplication::OnResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        return;
    }

    ExampleApplication::OnResize(width, height);
}

int main()
{
    RenderDocApplication application;
    application.Run();
}