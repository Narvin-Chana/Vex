// Modules do not compile in this file, due to issues with MSVC compiler.
// Windows includes are the cause!
#undef VEX_MODULES
#define VEX_MODULES 0
#include "PixEventsApplication.h"

#include <GLFWIncludes.h>
#include <VexPixEvents.h>

PixEventsApplication::PixEventsApplication()
    : ExampleApplication("PixEventsApplication")
{
    // Graphics debuggers have to be initialized before graphics device creation.
    PIX::Setup();

    graphics = std::make_unique<vex::Graphics>(vex::GraphicsCreateDesc{
        .platformWindow = { .windowHandle = GetPlatformWindowHandle(), .width = DefaultWidth, .height = DefaultHeight },
        .enableGPUDebugLayer = !VEX_SHIPPING,
        .enableGPUBasedValidation = !VEX_SHIPPING });
}

PixEventsApplication::~PixEventsApplication()
{
    PIX::Teardown();
}

void PixEventsApplication::Run()
{
    static bool hasCaptured = false;

    while (!glfwWindowShouldClose(window))
    {
        PollEvents();

        if (!hasCaptured)
        {
            PIX::StartCapture(vex::PlatformUtil::StringToWString("ExampleCapture.wpix"));

            PIX::EndCapture();
            VEX_LOG(vex::Info, "Capture frame with PIX");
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

void PixEventsApplication::OnResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        return;
    }

    ExampleApplication::OnResize(width, height);
}

int main()
{
    PixEventsApplication application;
    application.Run();
}