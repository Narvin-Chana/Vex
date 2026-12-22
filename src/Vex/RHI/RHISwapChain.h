#pragma once

#include <optional>

#include <Vex/Core/Containers/Span.h>
#include <Vex/Core/Formats.h>
#include <Vex/Core/FrameResource.h>
#include <Vex/Core/SwapChain.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHIObject.h>

namespace vex
{

struct SyncToken;
struct TextureDesc;

class RHISwapChain : public RHIObject
{
public:
    RHISwapChain(const RHISwapChain&) = delete;
    RHISwapChain& operator=(const RHISwapChain&) = delete;
    RHISwapChain(RHISwapChain&&) = delete;
    RHISwapChain& operator=(RHISwapChain&&) = delete;

    // Recreates the swapchain.
    void RecreateSwapChain(u32 width, u32 height);
    // Determines if the swapchain is valid or if it needs to be recreated.
    bool NeedsRecreation() const;
    bool CanRecreate();

    TextureDesc GetBackBufferTextureDescription() const;

    ColorSpace GetValidColorSpace(ColorSpace preferredColorSpace) const;

    std::unique_ptr<RHITexture> AcquireBackBuffer(u8 frameIndex);
    SyncToken Present(u8 frameIndex,
                      RHI& rhi,
                      NonNullPtr<RHICommandList> commandList,
                      Span<const SyncToken> dependencies);

    bool IsHDREnabled() const
    {
        return currentColorSpace != ColorSpace::sRGB;
    }

    bool IsColorSpaceStillSupported(SwapChainDesc& desc) const
    {
        // Determine what the best color space would be given current conditions
        ColorSpace bestColorSpace = GetValidColorSpace(desc.preferredColorSpace);

        // If the best color space differs from what we're currently using, we need to recreate
        return bestColorSpace == currentColorSpace;
    }

    ColorSpace GetCurrentColorSpace() const
    {
        return currentColorSpace;
    }

protected:
    RHISwapChain() = default;

    ColorSpace currentColorSpace = ColorSpace::sRGB;
    TextureFormat format = TextureFormat::BGRA8_UNORM;
};

} // namespace vex