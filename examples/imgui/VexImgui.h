#pragma once

#include <Vex.h>
#include <Vex/Native/VexNative.h>

#if VEX_VULKAN
#include <imgui_impl_vulkan.h>
#elif VEX_DX12
#include <imgui_impl_dx12.h>
#endif

struct ImGui_ImplVex_InitInfo
{
    vex::NonNullPtr<vex::Graphics> graphics;
    vex::FrameBuffering buffering;
    vex::TextureFormat renderTargetFormat;
    bool useSRGBOutputRenderTarget = false;
    vex::TextureFormat depthStencilFormat = vex::TextureFormat::UNKNOWN;
};

struct ImGui_ImplVex_Context
{
    vex::Graphics* graphics = nullptr;
#if VEX_VULKAN
    ::vk::UniqueSampler linearSampler;
    std::unordered_map<VkImageView, ImTextureID> imageCache;
#endif
};
inline ImGui_ImplVex_Context GImGuiVexContext;

inline void ImGui_ImplVex_Init(ImGui_ImplVex_InitInfo& data)
{
    vex::Graphics& graphics = *data.graphics;

    GImGuiVexContext.graphics = data.graphics;
#if VEX_VULKAN
    ImGui_ImplVulkan_InitInfo initInfo{};
    initInfo.ApiVersion = vex::GetNativeApiVersion(graphics);
    initInfo.Device = vex::GetNativeDevice(graphics);
    initInfo.Instance = vex::GetNativeInstance(graphics);
    initInfo.PhysicalDevice = vex::GetNativePhysicalDevice(graphics);
    initInfo.Queue = vex::GetNativeQueue(graphics, vex::QueueType::Graphics);
    initInfo.QueueFamily = vex::GetNativeQueueFamily(graphics, vex::QueueType::Graphics);
    initInfo.ImageCount = std::to_underlying(data.buffering);
    initInfo.MinImageCount = initInfo.ImageCount;
    initInfo.PipelineCache = vex::GetNativePipelineCache(graphics);
    initInfo.DescriptorPool = VK_NULL_HANDLE;
    initInfo.DescriptorPoolSize = IMGUI_IMPL_VULKAN_MINIMUM_SAMPLED_IMAGE_POOL_SIZE;
    initInfo.MinAllocationSize = 1024 * 1024;

    initInfo.UseDynamicRendering = true;
    ::vk::Format colorAttachmentFormat =
        vex::vk::TextureFormatToVulkan(data.renderTargetFormat, data.useSRGBOutputRenderTarget);
    ::vk::Format depthStencilFormat = vex::vk::TextureFormatToVulkan(data.depthStencilFormat, false);
    initInfo.PipelineInfoMain.PipelineRenderingCreateInfo =
        ::vk::PipelineRenderingCreateInfo{ .colorAttachmentCount = 1,
                                           .pColorAttachmentFormats = &colorAttachmentFormat,
                                           .depthAttachmentFormat = depthStencilFormat,
                                           .stencilAttachmentFormat = depthStencilFormat };

    ImGui_ImplVulkan_Init(&initInfo);

    ::vk::SamplerCreateInfo samplerCI{ .magFilter = ::vk::Filter::eLinear,
                                       .minFilter = ::vk::Filter::eLinear,
                                       .mipmapMode = ::vk::SamplerMipmapMode::eLinear,
                                       .addressModeU = ::vk::SamplerAddressMode::eClampToEdge,
                                       .addressModeV = ::vk::SamplerAddressMode::eClampToEdge,
                                       .addressModeW = ::vk::SamplerAddressMode::eClampToEdge,
                                       .maxAnisotropy = 1,
                                       .minLod = -1000,
                                       .maxLod = 1000 };

    auto sampler = vex::GetNativeDevice(graphics).createSamplerUnique(samplerCI);
    VEX_CHECK(sampler.result == ::vk::Result::eSuccess, "Vex Imgui: Failed to create the sampler");
    GImGuiVexContext.linearSampler = std::move(sampler.value);
#elif VEX_DX12
    static struct DescriptorHelper
    {
        std::unordered_map<size_t, vex::BindlessHandle> descriptorsMap;
        vex::Graphics& graphics;
    } helper{ .graphics = graphics };

    ImGui_ImplDX12_InitInfo initInfo;
    initInfo.Device = vex::GetNativeDevice(graphics);
    initInfo.CommandQueue = vex::GetNativeQueue(graphics, vex::QueueType::Graphics);
    initInfo.NumFramesInFlight = std::to_underlying(data.buffering);
    initInfo.RTVFormat = vex::dx12::TextureFormatToDXGI(data.renderTargetFormat, data.useSRGBOutputRenderTarget);
    initInfo.DSVFormat = vex::dx12::TextureFormatToDXGI(data.depthStencilFormat, false);

    // Descriptors callbacks to register and unregister handles.
    initInfo.SrvDescriptorHeap = vex::GetNativeDescriptorHeap(helper.graphics);
    initInfo.SrvDescriptorAllocFn =
        [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE* cpuHandle, D3D12_GPU_DESCRIPTOR_HANDLE* gpuHandle)
    {
        vex::BindlessHandle handle = vex::AllocateBindlessDescriptor(helper.graphics);
        *cpuHandle = vex::GetNativeCPUDescriptor(helper.graphics, handle);
        *gpuHandle = vex::GetNativeGPUDescriptor(helper.graphics, handle);
        helper.descriptorsMap[cpuHandle->ptr] = handle;
    };
    initInfo.SrvDescriptorFreeFn =
        [](ImGui_ImplDX12_InitInfo*, D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle, D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle)
    {
        vex::BindlessHandle handle = helper.descriptorsMap[cpuHandle.ptr];
        vex::FreeBindlessDescriptor(helper.graphics, handle);
        helper.descriptorsMap.erase(cpuHandle.ptr);
    };

    ImGui_ImplDX12_Init(&initInfo);
#endif
}

inline void ImGui_ImplVex_Shutdown()
{
#if VEX_VULKAN
    GImGuiVexContext = {};
    ImGui_ImplVulkan_Shutdown();
#elif VEX_DX12
    ImGui_ImplDX12_Shutdown();
#endif
}

inline void ImGui_ImplVex_RenderDrawData(ImDrawData* drawData, vex::CommandContext& ctx)
{
#if VEX_VULKAN
    ImGui_ImplVulkan_RenderDrawData(drawData, vex::GetNativeCommandBuffer(ctx));
#elif VEX_DX12
    ImGui_ImplDX12_RenderDrawData(drawData, vex::GetNativeCommandList(ctx));
#endif
    ctx.RestoreState();
}

inline void ImGui_ImplVex_NewFrame()
{
#if VEX_VULKAN
    ImGui_ImplVulkan_NewFrame();
#elif VEX_DX12
    ImGui_ImplDX12_NewFrame();
#endif
}

inline ImTextureID ImGui_ImplVex_ResolveTextureId(const vex::TextureBinding& binding)
{
    VEX_CHECK(GImGuiVexContext.graphics, "ImGui_ImplVex_Init must be called prior to this");
    VEX_CHECK(binding.texture.handle != vex::GInvalidTextureHandle,
              "Vex Imgui: Texture handle need to be valid to draw");

#if VEX_VULKAN
    ::vk::ImageView img = vex::GetNativeImageView(*GImGuiVexContext.graphics, binding);
    if (!GImGuiVexContext.imageCache.contains(img))
    {
        GImGuiVexContext.imageCache.insert({ img,
                                             (ImTextureID)ImGui_ImplVulkan_AddTexture(*GImGuiVexContext.linearSampler,
                                                                                      img,
                                                                                      VK_IMAGE_LAYOUT_GENERAL) });
    }
    return GImGuiVexContext.imageCache[img];
#elif VEX_DX12
    vex::BindlessHandle handle =
        binding.texture.GetBindlessView(vex::TextureViewDesc::Create(binding.texture.GetDesc(),
                                                                     binding.subresource,
                                                                     static_cast<vex::TextureUsage>(binding.usage),
                                                                     binding.isSRGB,
                                                                     binding.viewTypeOverride));
    return static_cast<ImTextureID>(vex::GetNativeGPUDescriptor(*GImGuiVexContext.graphics, handle).ptr);
#endif
}

namespace ImGui
{

inline void Image(const vex::TextureBinding& binding,
                  const ImVec2& image_size,
                  const ImVec2& uv0 = ImVec2(0, 0),
                  const ImVec2& uv1 = ImVec2(1, 1))
{
    ImTextureID registeredTexture = ImGui_ImplVex_ResolveTextureId(binding);
    Image(registeredTexture, image_size, uv0, uv1);
}

inline void Image(const vex::Texture& texture,
                  const ImVec2& image_size,
                  const ImVec2& uv0 = ImVec2(0, 0),
                  const ImVec2& uv1 = ImVec2(1, 1))
{
    Image(vex::TextureBinding{ .texture = texture, .usage = vex::TextureBindingUsage::ShaderRead },
          image_size,
          uv0,
          uv1);
}

} // namespace ImGui
