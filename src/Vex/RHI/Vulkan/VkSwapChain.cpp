#include "VkSwapChain.h"

#include <algorithm>
#include <utility>

#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/Synchronization.h>
#include <Vex/Core/Utility/Formattable.h>

#include <Vex/RHI/Vulkan/VkCommandList.h>
#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkFence.h>
#include <Vex/RHI/Vulkan/VkFormats.h>
#include <Vex/RHI/Vulkan/VkGPUContext.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>
#include <Vex/RHI/Vulkan/VkRHI.h>
#include <Vex/RHI/Vulkan/VkTexture.h>

namespace vex::vk
{

static VkSwapChainSupportDetails GetSwapChainSupportDetails(::vk::PhysicalDevice device, ::vk::SurfaceKHR surface)
{
    auto surfaceFormats = VEX_VK_CHECK <<= device.getSurfaceFormatsKHR(surface);
    auto surfacePresentModes = VEX_VK_CHECK <<= device.getSurfacePresentModesKHR(surface);
    auto surfaceCapabilities = VEX_VK_CHECK <<= device.getSurfaceCapabilitiesKHR(surface);

    return VkSwapChainSupportDetails{ surfaceCapabilities, surfaceFormats, surfacePresentModes };
}

static bool IsSwapChainSupported(::vk::PhysicalDevice device, ::vk::SurfaceKHR surface)
{
    return GetSwapChainSupportDetails(device, surface).IsValid();
}

static ::vk::PresentModeKHR GetBestPresentMode(const VkSwapChainSupportDetails& details, bool useVSync)
{
    // See for more info: https://docs.vulkan.org/refpages/latest/refpages/source/VkPresentModeKHR.html
    if (useVSync)
    {
        // with VSync we want to use eFifo or eMailbox which do not cause tearing to the screen
        // eMailbox is a bit better as it allows the app to keep rendering and always keeps the latest frame
        // whereas eFifo keeps the order and forces a wait before presenting if the queue is full
        auto it = std::ranges::find(details.presentModes, ::vk::PresentModeKHR::eMailbox);
        return it != details.presentModes.end() ? *it : ::vk::PresentModeKHR::eFifo;
    }

    // If not using VSync, we use eImmediate which never waits for the present to complete to swap the images.
    return ::vk::PresentModeKHR::eImmediate;
}

static ::vk::Extent2D GetBestSwapExtent(const VkSwapChainSupportDetails& details, u32 width, u32 height)
{
    if (details.capabilities.currentExtent.width != std::numeric_limits<u32>::max())
        return details.capabilities.currentExtent;

    ::vk::Extent2D actualExtent = { width, height };

    actualExtent.width = std::clamp(actualExtent.width,
                                    details.capabilities.minImageExtent.width,
                                    details.capabilities.maxImageExtent.width);
    actualExtent.height = std::clamp(actualExtent.height,
                                     details.capabilities.minImageExtent.height,
                                     details.capabilities.maxImageExtent.height);

    return actualExtent;
}

VkSwapChain::VkSwapChain(NonNullPtr<VkGPUContext> ctx, SwapChainDesc& desc, const PlatformWindow& platformWindow)
    : ctx{ ctx }
    , desc{ desc }
{
    VEX_ASSERT(IsSwapChainSupported(ctx->physicalDevice->physicalDevice, ctx->surface));
    RecreateSwapChain(platformWindow.width, platformWindow.height);

    const u32 maxSupportedImageCount =
        std::max(supportDetails.capabilities.minImageCount + 1, supportDetails.capabilities.maxImageCount);
    const u8 requestedImageCount = std::to_underlying(desc.frameBuffering);

    // Need to have at least the requested amount of swap chain images
    VEX_ASSERT(maxSupportedImageCount >= requestedImageCount);

    InitSwapchainResource(platformWindow.width, platformWindow.height);

    auto BinarySemaphoreCreator = [&ctx]
    {
        ::vk::SemaphoreTypeCreateInfoKHR createInfo{ .semaphoreType = ::vk::SemaphoreType::eBinary };
        auto semaphore = VEX_VK_CHECK <<= ctx->device->createSemaphoreUnique(::vk::SemaphoreCreateInfo{
            .pNext = &createInfo,
        });
        return semaphore;
    };

    std::ranges::generate_n(std::back_inserter(presentSemaphore), requestedImageCount, BinarySemaphoreCreator);
    std::ranges::generate_n(std::back_inserter(backbufferAcquisition), requestedImageCount, BinarySemaphoreCreator);
}

void VkSwapChain::InitSwapchainResource(u32 inWidth, u32 inHeight)
{
    ::vk::Extent2D extent = GetBestSwapExtent(supportDetails, inWidth, inHeight);
    width = extent.width;
    height = extent.height;

    const bool needsConcurrent = ctx->queueFamilyIndices.size() > 1;
    ::vk::SwapchainCreateInfoKHR swapChainCreateInfo{
        .surface = ctx->surface,
        .minImageCount = std::to_underlying(desc->frameBuffering),
        .imageFormat = surfaceFormat.format,
        .imageColorSpace = surfaceFormat.colorSpace,
        .imageExtent = extent,
        .imageArrayLayers = 1,
        .imageUsage = ::vk::ImageUsageFlagBits::eColorAttachment | ::vk::ImageUsageFlagBits::eTransferDst |
                      ::vk::ImageUsageFlagBits::eTransferSrc,
        .imageSharingMode = needsConcurrent ? ::vk::SharingMode::eConcurrent : ::vk::SharingMode::eExclusive,
        .queueFamilyIndexCount = needsConcurrent ? static_cast<u32>(ctx->queueFamilyIndices.size()) : 0,
        .pQueueFamilyIndices = needsConcurrent ? ctx->queueFamilyIndices.data() : nullptr,
        .preTransform = supportDetails.capabilities.currentTransform,
        .compositeAlpha = ::vk::CompositeAlphaFlagBitsKHR::eOpaque,
        .presentMode = presentMode,
        .clipped = ::vk::True,
        .oldSwapchain = swapchain ? *swapchain : nullptr,
    };

    swapchain = VEX_VK_CHECK <<= ctx->device->createSwapchainKHRUnique(swapChainCreateInfo);

    auto newImages = VEX_VK_CHECK <<= ctx->device->getSwapchainImagesKHR(*swapchain);
    if (newImages.size() != swapChainCreateInfo.minImageCount)
    {
        VEX_LOG(Warning, "Swapchain returned more images than requested for. This might cause instabilities");
    }

    // We're no longer out of date.
    swapchainIsInErrorState = false;
}

::vk::SurfaceFormatKHR VkSwapChain::GetBestSurfaceFormat(const VkSwapChainSupportDetails& details)
{
    ::vk::Format requestedFormat =
        TextureFormatToVulkan(ColorSpaceToSwapChainFormat(currentColorSpace, desc->useHDRIfSupported), false);

    ::vk::ColorSpaceKHR requestedColorSpace;
    switch (currentColorSpace)
    {
    case ColorSpace::HDR10:
        requestedColorSpace = ::vk::ColorSpaceKHR::eHdr10St2084EXT;
        break;
    case ColorSpace::scRGB:
        // Not 100% sure about if this is the one that maps to what we want (especially with the Linear/NonLinear
        // aspect).
        requestedColorSpace = ::vk::ColorSpaceKHR::eExtendedSrgbLinearEXT;
        break;
    case ColorSpace::sRGB:
    default:
        requestedColorSpace = ::vk::ColorSpaceKHR::eSrgbNonlinear;
        break;
    }

    for (const ::vk::SurfaceFormatKHR& availableFormat : details.formats)
    {
        if (availableFormat.format == requestedFormat && availableFormat.colorSpace == requestedColorSpace)
        {
            return availableFormat;
        }
    }

    VEX_LOG(Fatal, "Format \"{}\" not supported", ::vk::to_string(requestedFormat));
    std::unreachable();
}

} // namespace vex::vk

namespace vex
{

void RHISwapChain::RecreateSwapChain(u32 width, u32 height)
{
    auto& self = Impl();
    VEX_ASSERT(width != 0 && height != 0);
    self.supportDetails = vk::GetSwapChainSupportDetails(self.ctx->physicalDevice->physicalDevice, self.ctx->surface);
    currentColorSpace = GetValidColorSpace(self.desc->preferredColorSpace);
    self.surfaceFormat = self.GetBestSurfaceFormat(self.supportDetails);

    self.presentMode = GetBestPresentMode(self.supportDetails, self.desc->useVSync);

    if (!self.desc->useHDRIfSupported || currentColorSpace == self.desc->preferredColorSpace)
    {
        VEX_LOG(Info,
                "SwapChain uses the format ({}) with color space {}.",
                self.surfaceFormat.format,
                currentColorSpace);
    }
    else
    {
        VEX_LOG(Warning,
                "The user-preferred swapchain color space ({}) is not supported by your current display. Falling back "
                "to format {} "
                "with color space {} instead.",
                self.desc->preferredColorSpace,
                self.surfaceFormat.format,
                currentColorSpace);
    }

    if (self.supportDetails.capabilities.currentExtent.width == 0 ||
        self.supportDetails.capabilities.currentExtent.height == 0)
    {
        return;
    }

    self.InitSwapchainResource(width, height);
}

bool RHISwapChain::NeedsRecreation() const
{
    auto& self = Impl();
    // Update support details.
    const ::vk::PresentModeKHR newPresentMode = GetBestPresentMode(self.supportDetails, self.desc->useVSync);
    const bool needsRecreationDueToVSync = newPresentMode != self.presentMode;

    return self.swapchainIsInErrorState || needsRecreationDueToVSync || !IsColorSpaceStillSupported(*self.desc) ||
           (!self.desc->useHDRIfSupported && IsHDREnabled());
}

bool RHISwapChain::CanRecreate()
{
    auto& self = Impl();
    self.supportDetails = vk::GetSwapChainSupportDetails(self.ctx->physicalDevice->physicalDevice, self.ctx->surface);

    return NeedsRecreation() && self.supportDetails.capabilities.currentExtent.width != 0 &&
           self.supportDetails.capabilities.currentExtent.height != 0;
}

TextureDesc RHISwapChain::GetBackBufferTextureDescription() const
{
    auto& self = Impl();
    return TextureDesc{
        .name = "backbuffer",
        .type = TextureType::Texture2D,
        .format = vk::VulkanToTextureFormat(self.surfaceFormat.format),
        .width = self.width,
        .height = self.height,
        .depthOrSliceCount = 1,
        .mips = 1,
        .usage = TextureUsage::RenderTarget | TextureUsage::ShaderRead,
    };
}

ColorSpace RHISwapChain::GetValidColorSpace(ColorSpace preferredColorSpace) const
{
    auto& self = Impl();
    if (!self.desc->useHDRIfSupported)
    {
        return ColorSpace::sRGB;
    }

    // Query current surface formats to see what's actually supported
    auto surfaceFormats = VEX_VK_CHECK <<=
        self.ctx->physicalDevice->physicalDevice.getSurfaceFormatsKHR(self.ctx->surface);

    // Helper to check if a specific color space is supported
    auto IsColorSpaceSupported = [&surfaceFormats](::vk::ColorSpaceKHR colorSpace) -> bool
    {
        return std::ranges::any_of(surfaceFormats,
                                   [colorSpace](const ::vk::SurfaceFormatKHR& format)
                                   { return format.colorSpace == colorSpace; });
    };

    // Try to find the preferred color space
    ::vk::ColorSpaceKHR preferredVkColorSpace;
    switch (preferredColorSpace)
    {
    case ColorSpace::HDR10:
        preferredVkColorSpace = ::vk::ColorSpaceKHR::eHdr10St2084EXT;
        break;
    case ColorSpace::scRGB:
        preferredVkColorSpace = ::vk::ColorSpaceKHR::eExtendedSrgbLinearEXT;
        break;
    case ColorSpace::sRGB:
    default:
        preferredVkColorSpace = ::vk::ColorSpaceKHR::eSrgbNonlinear;
        break;
    }

    if (IsColorSpaceSupported(preferredVkColorSpace))
    {
        return preferredColorSpace;
    }

    // Fallback: try other HDR formats in order of preference
    if (IsColorSpaceSupported(::vk::ColorSpaceKHR::eHdr10St2084EXT))
    {
        return ColorSpace::HDR10;
    }

    if (IsColorSpaceSupported(::vk::ColorSpaceKHR::eExtendedSrgbLinearEXT))
    {
        return ColorSpace::scRGB;
    }

    // Final fallback to sRGB
    return ColorSpace::sRGB;
}

std::unique_ptr<RHITexture> RHISwapChain::AcquireBackBuffer(u8 frameIndex)
{
    auto& self = Impl();
    // Acquire the next backbuffer image.
    auto res = self.ctx->device->acquireNextImageKHR(*self.swapchain,
                                                     std::numeric_limits<u64>::max(),
                                                     *self.backbufferAcquisition[frameIndex],
                                                     VK_NULL_HANDLE,
                                                     &self.currentBackbufferId);
    if (res == ::vk::Result::eErrorOutOfDateKHR || res == ::vk::Result::eSuboptimalKHR)
    {
        self.swapchainIsInErrorState = true;
        return {};
    }

    VEX_VK_CHECK << res;

    // Return the acquired backbuffer.
    auto backbufferImages = VEX_VK_CHECK <<= self.ctx->device->getSwapchainImagesKHR(*self.swapchain);

    TextureDesc textureDesc = GetBackBufferTextureDescription();
    textureDesc.name = std::format("backbuffer_{}", self.currentBackbufferId);
    return std::make_unique<vk::VkTexture>(self.ctx,
                                           std::move(textureDesc),
                                           backbufferImages[self.currentBackbufferId]);
}

SyncToken RHISwapChain::Present(u8 frameIndex,
                                RHI& rhi,
                                NonNullPtr<RHICommandList> commandList,
                                Span<const SyncToken> dependencies)
{
    auto& self = Impl();
    ::vk::CommandBufferSubmitInfo cmdBufferSubmitInfo{ .commandBuffer = commandList->Impl().GetNativeCommandList() };

    // Before rendering the graphics queue, we must wait for acquireImage to be done.
    // This equates to waiting on the backbufferAcquisition binary semaphore of this backbuffer.
    std::vector<::vk::SemaphoreSubmitInfo> waitSemaphores{ {
        .semaphore = *self.backbufferAcquisition[frameIndex],
        .stageMask = ::vk::PipelineStageFlagBits2::eColorAttachmentOutput,
    } };
    // Also wait for work on other queues which wrote to the present texture.
    for (const SyncToken& dependency : dependencies)
    {
        rhi.Impl().AddDependencyWait(waitSemaphores, dependency);
    }

    // Signal the present binary semaphore (we only want to present once rendering work is done).
    ::vk::SemaphoreSubmitInfo presentSignalInfo = {
        .semaphore = *self.presentSemaphore[self.currentBackbufferId],
        .stageMask = ::vk::PipelineStageFlagBits2::eAllCommands,
    };

    SyncToken syncToken = rhi.Impl().SubmitToQueue(commandList->GetQueue(),
                                                   { &cmdBufferSubmitInfo, 1 },
                                                   waitSemaphores,
                                                   { presentSignalInfo });

    // Present now that we've submitted the present copy work.
    ::vk::PresentInfoKHR presentInfo = {
        .waitSemaphoreCount = 1,
        .pWaitSemaphores = &*self.presentSemaphore[self.currentBackbufferId],
        .swapchainCount = 1,
        .pSwapchains = &*self.swapchain,
        .pImageIndices = &self.currentBackbufferId,
    };

    auto res = self.ctx->graphicsPresentQueue->queue.presentKHR(presentInfo);
    if (res == ::vk::Result::eErrorOutOfDateKHR || res == ::vk::Result::eSuboptimalKHR)
    {
        self.swapchainIsInErrorState = true;
    }
    else
    {
        VEX_VK_CHECK << res;
    }

    return syncToken;
}

} // namespace vex
