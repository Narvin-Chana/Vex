#include <VexImgui.h>

// Include order here is important when using C++20 modules, VexImgui.h reaches into the insides of Vex to access
// RHI-impl specific classes/types. In order to still be able to use modules for the rest of vex, the #include should
// come first.
#include "ImGuiApplication.h"

#include <GLFWIncludes.h>
#include <imgui_impl_glfw.h>

ImGuiApplication::ImGuiApplication()
    : ExampleApplication("ImGuiApplication")
{
    graphics = std::make_unique<vex::Graphics>(vex::GraphicsCreateDesc{
        .platformWindow = { .windowHandle = GetPlatformWindowHandle(), .width = DefaultWidth, .height = DefaultHeight },
        .useSwapChain = true,
        .swapChainDesc = { .frameBuffering = FrameBuffering },
        .enableGPUDebugLayer = !VEX_SHIPPING,
        .enableGPUBasedValidation = !VEX_SHIPPING });

    CreateLastFrameTexture();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGui_ImplGlfw_InitForOther(window, true);

    ImGui_ImplVex_InitInfo initInfo{
        .graphics = vex::NonNullPtr{ graphics.get() },
        .buffering = FrameBuffering,
        .renderTargetFormat = graphics->GetCurrentPresentTexture().GetDesc().format,
    };
    ImGui_ImplVex_Init(initInfo);
}

ImGuiApplication::~ImGuiApplication()
{
    ImGui_ImplVex_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

void ImGuiApplication::Run()
{
    while (!glfwWindowShouldClose(window))
    {
        PollEvents();

        vex::Texture presentTexture = graphics->GetCurrentPresentTexture();

        auto ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);

        graphics->Submit(ctx);

        RenderImGui();

        graphics->Present();
    }
}
void ImGuiApplication::RenderImGui()
{
    ImGui_ImplVex_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    // Call all user imgui calls
    ImGui::ShowDemoWindow();

    if (ImGui::Begin("Last Frame"))
    {
        const ImVec2 size = ImGui::GetContentRegionAvail();
        ImGui::Image(lastFrameTexture, size);
    }
    ImGui::End();

    // Render resolves all internal ImGui code.
    // It does not touch the graphics API at all.
    ImGui::Render();

    // Render ImGui to the present texture.
    vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);

    vex::Texture presentTexture = graphics->GetCurrentPresentTexture();

    // ImGui renders to the texture that is currently set as render target. In this case we want to render
    // directly to the present texture.
    std::array renderTargets = { vex::RenderTargetBinding{
        .texture = presentTexture,
        .loadOp = vex::LoadOp::Clear,
        .clearValue = vex::TextureClearValue{ .color = { 0, 0, 0, 0 } },
    } };
    ctx.Barrier(presentTexture, vex::Access::Undefined, vex::Access::ColorTarget);
    ctx.BeginRendering({ .renderTargets = renderTargets });
    ImGui_ImplVex_RenderDrawData(ImGui::GetDrawData(), ctx);
    ctx.EndRendering();

    // Keep a copy of this frame, which is displayed by the next one.
    ctx.Barrier(presentTexture, vex::Access::ColorTarget, vex::Access::CopyRead);
    ctx.Barrier(lastFrameTexture, vex::Access::PixelRead, vex::Access::CopyWrite);
    ctx.Copy(presentTexture, lastFrameTexture);
    ctx.Barrier(lastFrameTexture, vex::Access::CopyWrite, vex::Access::PixelRead);
    ctx.Barrier(presentTexture, vex::Access::CopyRead, vex::Access::Present);

    // Submit our command context.
    graphics->Submit(ctx);
}

void ImGuiApplication::OnResize(int width, int height)
{
    if (width == 0 || height == 0)
    {
        return;
    }

    graphics->DestroyTexture(lastFrameTexture);

    ExampleApplication::OnResize(width, height);

    CreateLastFrameTexture();
}

void ImGuiApplication::CreateLastFrameTexture()
{
    lastFrameTexture = graphics->CreateTexture(
        vex::TextureDesc::CreateTexture2DDesc("PrevFrame", vex::TextureFormat::BGRA8_UNORM, width, height));

    // The first frame reads the texture before anything is copied to it.
    vex::CommandContext ctx = graphics->CreateCommandContext(vex::QueueType::Graphics);
    ctx.Barrier(lastFrameTexture, vex::Access::Undefined, vex::Access::CopyWrite);
    ctx.ClearTexture(lastFrameTexture);
    ctx.Barrier(lastFrameTexture, vex::Access::CopyWrite, vex::Access::PixelRead);
    graphics->Submit(ctx);
}

int main()
{
    ImGuiApplication application;
    application.Run();
}