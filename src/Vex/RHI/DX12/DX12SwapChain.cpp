#include "DX12SwapChain.h"

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/Windows/HRChecker.h>
#include <Vex/Core/Utility/Formattable.h>

#include <Vex/RHI/Synchronization.h>

#include <Vex/RHI/DX12/DX12CommandList.h>
#include <Vex/RHI/DX12/DX12Formats.h>
#include <Vex/RHI/DX12/DX12PhysicalDevice.h>
#include <Vex/RHI/DX12/DX12RHI.h>
#include <Vex/RHI/DX12/DX12Texture.h>
#include <Vex/RHI/DX12/DXGIFactory.h>

namespace vex::dx12
{

namespace DX12SwapChain_Internal
{

static ColorSpace DXGIToColorSpace(DXGI_COLOR_SPACE_TYPE dxgiColorSpace)
{
    switch (dxgiColorSpace)
    {
    case DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020:
        return ColorSpace::HDR10;
    case DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709:
        return ColorSpace::scRGB;
    case DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709:
    default:
        return ColorSpace::sRGB;
    }
}

static DXGI_COLOR_SPACE_TYPE ColorSpaceToDXGI(ColorSpace colorSpace)
{
    switch (colorSpace)
    {
    case ColorSpace::HDR10:
        return DXGI_COLOR_SPACE_RGB_FULL_G2084_NONE_P2020;
    case ColorSpace::scRGB:
        return DXGI_COLOR_SPACE_RGB_FULL_G10_NONE_P709;
    case ColorSpace::sRGB:
    default:
        return DXGI_COLOR_SPACE_RGB_FULL_G22_NONE_P709;
    }
}

} // namespace DX12SwapChain_Internal

DX12SwapChain::DX12SwapChain(NonNullPtr<DX12GPUContext> ctx,
                             SwapChainDesc& desc,
                             const ComPtr<ID3D12CommandQueue>& graphicsCommandQueue,
                             const PlatformWindow& platformWindow)
    : ctx{ ctx }
    , desc(desc)
    , graphicsCommandQueue(graphicsCommandQueue)
    , windowHandle(platformWindow.windowHandle)
{
    RecreateSwapChain(platformWindow.width, platformWindow.height);
}

DX12SwapChain::~DX12SwapChain() = default;

DXGI_FORMAT DX12SwapChain::GetDXGIFormat() const
{
    auto ValidateFlipModelSupportedFormats = [](DXGI_FORMAT format)
    {
        return
            // sRGB color space
            format == DXGI_FORMAT_B8G8R8A8_UNORM || format == DXGI_FORMAT_R8G8B8A8_UNORM ||
            // scRGB color space
            format == DXGI_FORMAT_R16G16B16A16_FLOAT ||
            // HDR10 color space
            format == DXGI_FORMAT_R10G10B10A2_UNORM;
    };

    // DX12's preference for swapchains is to use the non-srgb format, and then use SRGB format when creating views.
    static constexpr bool AllowSRGBSwapChainFormat = false;
    DXGI_FORMAT nativeFormat = TextureFormatToDXGI(format, AllowSRGBSwapChainFormat);

    if (!ValidateFlipModelSupportedFormats(nativeFormat))
    {
        VEX_LOG(Fatal, "Invalid swapchain format for the _FLIP_ swap mode.");
    }

    return nativeFormat;
}

DXGI_OUTPUT_DESC1 DX12SwapChain::GetBestOutputDesc() const
{
    // This code was inspired by the DirectX-Graphics sample for HDR rendering (D3D12HDR).

    // IsCurrent returns false when the monitor's color state has changed (eg: unplugging monitor, changing OS HDR
    // setting).
    DXGIFactory::InitializeDXGIFactory();

    ComPtr<IDXGIAdapter4> adapter4;

    ComPtr<IDXGIAdapter1> adapter;
    // Get a fresh adapter from the current factory (since it could have been changed).
    for (UINT adapterIndex = 0; DXGIFactory::dxgiFactory->EnumAdapters1(adapterIndex, &adapter) != DXGI_ERROR_NOT_FOUND;
         ++adapterIndex)
    {
        DXGI_ADAPTER_DESC1 adapterDesc;
        adapter->GetDesc1(&adapterDesc);

        // Find the same adapter (match by LUID or device ID).
        DXGI_ADAPTER_DESC1 cachedDesc;
        chk << ctx->physicalDevice->adapter->GetDesc1(&cachedDesc);

        if (adapterDesc.AdapterLuid.LowPart == cachedDesc.AdapterLuid.LowPart &&
            adapterDesc.AdapterLuid.HighPart == cachedDesc.AdapterLuid.HighPart)
        {
            // This is our adapter, get the IDXGIAdapter4 interface.
            adapter.As(&adapter4);
            break;
        }
    }

    // If we didn't find it via enumeration, fall back to the cached adapter.
    if (!adapter4)
    {
        adapter4 = ctx->physicalDevice->adapter;
    }
    // Otherwise, update the adapter physical device's adapter with its new version.
    else
    {
        ctx->physicalDevice->adapter = adapter4;
    }

    auto ComputeIntersectionArea = [](i32 ax1, i32 ay1, i32 ax2, i32 ay2, i32 bx1, i32 by1, i32 bx2, i32 by2) -> i32
    {
        return std::max(0, std::min(ax2, bx2) - std::max(ax1, bx1)) *
               std::max(0, std::min(ay2, by2) - std::max(ay1, by1));
    };

    RECT windowBounds;
    GetWindowRect(std::get<PlatformWindowHandle::WindowsHandle>(windowHandle.handle).window, &windowBounds);

    // Get the retangle bounds of the app window
    i32 ax1 = windowBounds.left;
    i32 ay1 = windowBounds.top;
    i32 ax2 = windowBounds.right;
    i32 ay2 = windowBounds.bottom;

    u32 i = 0;
    ComPtr<IDXGIOutput> currentOutput;
    ComPtr<IDXGIOutput> bestOutput;
    float bestIntersectArea = -1;
    while (adapter4->EnumOutputs(i, &currentOutput) != DXGI_ERROR_NOT_FOUND)
    {
        // Get the rectangle bounds of current output
        DXGI_OUTPUT_DESC outputDesc{};
        chk << currentOutput->GetDesc(&outputDesc);
        auto [left, top, right, bottom] = outputDesc.DesktopCoordinates;
        i32 bx1 = left;
        i32 by1 = top;
        i32 bx2 = right;
        i32 by2 = bottom;

        // Compute the intersection
        i32 intersectArea = ComputeIntersectionArea(ax1, ay1, ax2, ay2, bx1, by1, bx2, by2);
        if (intersectArea > bestIntersectArea)
        {
            bestOutput = currentOutput;
            bestIntersectArea = static_cast<float>(intersectArea);
        }

        ++i;
    }

    ComPtr<IDXGIOutput6> output6;
    chk << bestOutput.As(&output6);
    DXGI_OUTPUT_DESC1 outputDesc{};
    chk << output6->GetDesc1(&outputDesc);

    return outputDesc;
}

void DX12SwapChain::ApplyColorSpace() const
{
    DXGI_COLOR_SPACE_TYPE dxgiColorSpace = DX12SwapChain_Internal::ColorSpaceToDXGI(currentColorSpace);
    chk << swapChain->SetColorSpace1(dxgiColorSpace);
}

u8 DX12SwapChain::GetBackBufferCount(FrameBuffering frameBuffering)
{
    return std::max<u8>(2, std::to_underlying(frameBuffering));
}

} // namespace vex::dx12

namespace vex
{

TextureDesc RHISwapChain::GetBackBufferTextureDescription() const
{
    return const_cast<RHISwapChain&>(*this).AcquireBackBuffer(0)->GetDesc();
}

bool RHISwapChain::NeedsRecreation() const
{
    auto& desc = Impl().desc;
    return
        // Recreate the swapchain if the current swapchain's color space no longer matches the color space of the
        // output.
        !IsColorSpaceStillSupported(*desc) ||
        // Or if we're outputting as HDR, but the swapchain desc no longer allows this.
        (!desc->useHDRIfSupported && IsHDREnabled());
}

bool RHISwapChain::CanRecreate()
{
    // We can always recreate the DX12 swapchain.
    return true;
}

void RHISwapChain::RecreateSwapChain(u32 width, u32 height)
{
    auto& desc = Impl().desc;
    auto& graphicsCommandQueue = Impl().graphicsCommandQueue;
    auto& swapChain = Impl().swapChain;
    auto& windowHandle = Impl().windowHandle;
    currentColorSpace = GetValidColorSpace(desc->preferredColorSpace);
    format = ColorSpaceToSwapChainFormat(currentColorSpace, desc->useHDRIfSupported);

    if (!desc->useHDRIfSupported || currentColorSpace == desc->preferredColorSpace)
    {
        VEX_LOG(Info, "SwapChain now uses the format ({}) with color space {}.", format, currentColorSpace);
    }
    else
    {
        VEX_LOG(Warning,
                "The user-preferred swapchain color space ({}) is not supported by your current display. Falling back "
                "to format {} with color space {} instead.",
                desc->preferredColorSpace,
                format,
                currentColorSpace);
    }

    DXGI_FORMAT nativeFormat = Impl().GetDXGIFormat();

    // First time we have to create it from scratch, all subsequent times we can just call resize.
    if (!swapChain)
    {
        DXGI_SWAP_CHAIN_DESC1 nativeSwapChainDesc{
            .Width = width,
            .Height = height,
            .Format = nativeFormat,
            .Stereo = false,
            .SampleDesc = { .Count = 1, .Quality = 0 },
            .BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT,
            .BufferCount = Impl().GetBackBufferCount(desc->frameBuffering),
            .Scaling = DXGI_SCALING_STRETCH,
            .SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD,
            .AlphaMode = DXGI_ALPHA_MODE_IGNORE,
            .Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING,
        };

        swapChain = dx12::DXGIFactory::CreateSwapChain(
            nativeSwapChainDesc,
            graphicsCommandQueue,
            std::get<PlatformWindowHandle::WindowsHandle>(windowHandle.handle).window);
    }
    else
    {
        chk << swapChain->ResizeBuffers(Impl().GetBackBufferCount(desc->frameBuffering),
                                        width,
                                        height,
                                        nativeFormat,
                                        DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH | DXGI_SWAP_CHAIN_FLAG_ALLOW_TEARING);
    }

    Impl().ApplyColorSpace();
}

ColorSpace RHISwapChain::GetValidColorSpace(ColorSpace preferredColorSpace) const
{
    auto& desc = Impl().desc;
    if (!desc->useHDRIfSupported)
    {
        return ColorSpace::sRGB;
    }

    // If the preferred is not supported, instead fallback to the output's recommended color space.
    const DXGI_OUTPUT_DESC1 outputDesc = Impl().GetBestOutputDesc();
    const ColorSpace recommendedColorSpace = dx12::DX12SwapChain_Internal::DXGIToColorSpace(outputDesc.ColorSpace);
    const bool isHDRColorSpace = recommendedColorSpace != ColorSpace::sRGB;
    // HDR color spaces being available means we can use any user-preferred color space.
    if (isHDRColorSpace)
    {
        return preferredColorSpace;
    }

    // Final fallback to sRGB
    return ColorSpace::sRGB;
}

std::unique_ptr<RHITexture> RHISwapChain::AcquireBackBuffer(u8 frameIndex)
{
    auto& ctx = Impl().ctx;
    auto& swapChain = Impl().swapChain;
    u32 backBufferIndex = swapChain->GetCurrentBackBufferIndex();
    dx12::ComPtr<ID3D12Resource> backBuffer;
    chk << swapChain->GetBuffer(backBufferIndex, IID_PPV_ARGS(&backBuffer));
    return std::make_unique<dx12::DX12Texture>(ctx, std::format("BackBuffer_{}", backBufferIndex), backBuffer);
}

SyncToken RHISwapChain::Present(u8 frameIndex,
                                RHI& rhi,
                                NonNullPtr<RHICommandList> commandList,
                                Span<const SyncToken> dependencies)
{
    auto& desc = Impl().desc;
    auto& swapChain = Impl().swapChain;
    // Ignore the SyncToken of this function.
    // We instead return the sync token post-present.
    rhi.Submit({ &commandList, 1 }, dependencies);

    DXGI_SWAP_CHAIN_FULLSCREEN_DESC swapChainFullscreenDesc;
    chk << swapChain->GetFullscreenDesc(&swapChainFullscreenDesc);
    const bool isFullscreen = !swapChainFullscreenDesc.Windowed;

    chk << swapChain->Present(desc->useVSync, (!desc->useVSync && !isFullscreen) ? DXGI_PRESENT_ALLOW_TEARING : 0);

    RHIFence& fence = rhi.Impl().GetFence(QueueType::Graphics);
    u64 signalValue = fence.nextSignalValue++;
    chk << rhi.Impl().GetNativeQueue(QueueType::Graphics)->Signal(fence.Impl().fence.Get(), signalValue);

    return { QueueType::Graphics, signalValue };
}

} // namespace vex
