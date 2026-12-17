#pragma once

#include <Vex/Core/Platform/PlatformWindow.h>

#include <Vex/RHI/QueueType.h>
#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHISwapChain.h>

#include <Vex/RHI/DX12/DX12Headers.h>

namespace vex
{
struct PlatformWindow;
} // namespace vex

namespace vex::dx12
{
struct DX12GPUContext;

class DX12SwapChain final : public RHISwapChainBase
{
public:
    DX12SwapChain(NonNullPtr<DX12GPUContext> ctx,
                  SwapChainDesc& desc,
                  const ComPtr<ID3D12CommandQueue>& graphicsCommandQueue,
                  const PlatformWindow& platformWindow);
    ~DX12SwapChain();

    virtual void RecreateSwapChain(u32 width, u32 height) override;

    virtual TextureDesc GetBackBufferTextureDescription() const override;

    virtual bool NeedsRecreation() const override;
    virtual bool CanRecreate() override;

    virtual ColorSpace GetValidColorSpace(ColorSpace preferredColorSpace) const override;

    virtual std::unique_ptr<RHITexture> AcquireBackBuffer(u8 frameIndex) override;
    virtual SyncToken Present(u8 frameIndex,
                              RHI& rhi,
                              NonNullPtr<RHICommandList> commandList,
                              Span<const SyncToken> dependencies) override;

private:
    DXGI_FORMAT GetDXGIFormat() const;
    DXGI_OUTPUT_DESC1 GetBestOutputDesc() const;

    void ApplyColorSpace() const;

    static u8 GetBackBufferCount(FrameBuffering frameBuffering);

    NonNullPtr<DX12GPUContext> ctx;
    NonNullPtr<SwapChainDesc> desc;
    ComPtr<ID3D12CommandQueue> graphicsCommandQueue;
    ComPtr<IDXGISwapChain4> swapChain;

    PlatformWindowHandle windowHandle;
};

} // namespace vex::dx12