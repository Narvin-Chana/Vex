#pragma once

#include <Vex/Core/Utility/NonNullPtr.h>

#include <Vex/RHI/RHIFwd.h>
#include <Vex/RHI/RHISwapChain.h>

#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>

namespace vex
{
struct PlatformWindow;
} // namespace vex

namespace vex::vk
{

struct VkSwapChainSupportDetails
{
    ::vk::SurfaceCapabilitiesKHR capabilities;
    std::vector<::vk::SurfaceFormatKHR> formats;
    std::vector<::vk::PresentModeKHR> presentModes;

    bool IsValid() const
    {
        return !formats.empty() && !presentModes.empty();
    }
};

class VkSwapChain final : public RHISwapChain
{
public:
public:
    VkSwapChain(NonNullPtr<VkGPUContext> ctx, SwapChainDesc& desc, const PlatformWindow& platformWindow);

    void InitSwapchainResource(u32 width, u32 height);
    ::vk::SurfaceFormatKHR GetBestSurfaceFormat(const VkSwapChainSupportDetails& details);

    NonNullPtr<VkGPUContext> ctx;
    NonNullPtr<SwapChainDesc> desc;

    VkSwapChainSupportDetails supportDetails;
    ::vk::PresentModeKHR presentMode;
    ::vk::SurfaceFormatKHR surfaceFormat;

    ::vk::UniqueSwapchainKHR swapchain;

    // Used to wait for acquisition of the next frame's backbuffer image.
    std::vector<::vk::UniqueSemaphore> backbufferAcquisition;
    // Used to wait for all command lists to finish before presenting.
    std::vector<::vk::UniqueSemaphore> presentSemaphore;

    bool swapchainIsInErrorState = false;

    u32 currentBackbufferId = 0;
    u32 width, height;
};

} // namespace vex::vk

template <>
struct vex::RHIImplType<vex::RHISwapChain>
{
    using Type = vk::VkSwapChain;
};
