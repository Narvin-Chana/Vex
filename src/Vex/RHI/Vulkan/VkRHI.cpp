#include "VkRHI.h"

#include <algorithm>
#include <set>
#include <utility>
#include <variant>

#include <Vex/Core/Logger.h>
#include <Vex/Core/Platform/PlatformWindow.h>
#include <Vex/Core/Types.h>
#include <Vex/Core/Utility/Visitor.h>
#include <VexMacros.h>

#include <Vex/RHI/AccelerationStructure.h>
#include <Vex/RHI/Buffer.h>
#include <Vex/RHI/PhysicalDevice.h>
#include <Vex/RHI/RHICommandList.h>
#include <Vex/RHI/RHIImpl/RHIAllocator.h>
#include <Vex/RHI/RHIImpl/RHICommandList.h>
#include <Vex/RHI/RHIImpl/RHICommandPool.h>
#include <Vex/RHI/RHIImpl/RHIDescriptorPool.h>
#include <Vex/RHI/RHIImpl/RHIFence.h>
#include <Vex/RHI/RHIImpl/RHIPipelineState.h>
#include <Vex/RHI/RHIImpl/RHIResourceLayout.h>
#include <Vex/RHI/RHIImpl/RHISwapChain.h>
#include <Vex/RHI/RHIImpl/RHITimestampQueryPool.h>
#include <Vex/RHI/RHIPhysicalDevice.h>
#include <Vex/RHI/RHIPipelineState.h>
#include <Vex/RHI/Synchronization.h>
#include <Vex/RHI/Texture.h>

#include <Vex/RHI/Vulkan/VkAccelerationStructure.h>
#include <Vex/RHI/Vulkan/VkBuffer.h>
#include <Vex/RHI/Vulkan/VkCommandQueue.h>
#include <Vex/RHI/Vulkan/VkDebug.h>
#include <Vex/RHI/Vulkan/VkErrorHandler.h>
#include <Vex/RHI/Vulkan/VkExtensions.h>
#include <Vex/RHI/Vulkan/VkHeaders.h>
#include <Vex/RHI/Vulkan/VkPhysicalDevice.h>
#include <Vex/RHI/Vulkan/VkTexture.h>

VULKAN_HPP_DEFAULT_DISPATCH_LOADER_DYNAMIC_STORAGE

namespace vex::vk
{

struct DispatcherLifetime
{
    ::vk::Instance rhiInstance;
    ::vk::UniqueInstance tmpInstance;

    DispatcherLifetime()
    {
        VULKAN_HPP_DEFAULT_DISPATCHER = {};
        VULKAN_HPP_DEFAULT_DISPATCHER.init();
        tmpInstance = VEX_VK_CHECK <<= ::vk::createInstanceUnique({});
        VULKAN_HPP_DEFAULT_DISPATCHER.init(*tmpInstance);
    }

    ::vk::Instance GetInstance()
    {
        if (rhiInstance)
        {
            return rhiInstance;
        }

        if (!tmpInstance)
        {
            tmpInstance = VEX_VK_CHECK <<= ::vk::createInstanceUnique({});
            VULKAN_HPP_DEFAULT_DISPATCHER.init(*tmpInstance);
        }

        return *tmpInstance;
    }

    void SetInstance(::vk::Instance instance)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.init(instance);
        rhiInstance = instance;
        tmpInstance.reset();
    }

    void SetDevice(::vk::Device device)
    {
        VULKAN_HPP_DEFAULT_DISPATCHER.init(device);
    }
};

static DispatcherLifetime GDispatcherLifetime{};

VkRHI::VkRHI(const PlatformWindowHandle& windowHandle, bool enableGPUDebugLayer, bool enableGPUBasedValidation)
{
    // Reset global dispatcher, avoids potentially using stale pointers if a VulkanRHI was created previously.
    ::vk::ApplicationInfo appInfo{
        .pApplicationName = "Vex Vulkan App",
        .applicationVersion = VK_MAKE_VERSION(1, 0, 0),
        .pEngineName = "Vex Vulkan App",
        .engineVersion = VK_MAKE_VERSION(1, 0, 0),
        .apiVersion = VK_API_VERSION_1_3,
    };

    std::vector<const char*> layers;
    if (enableGPUBasedValidation)
    {
        layers.push_back("VK_LAYER_KHRONOS_validation");
    }

    // Enumerate available extensions
    u32 extensionPropertiesCount;
    VEX_VK_CHECK << ::vk::enumerateInstanceExtensionProperties(nullptr, &extensionPropertiesCount, nullptr);
    std::vector<::vk::ExtensionProperties> extensionProperties(extensionPropertiesCount);
    VEX_VK_CHECK << ::vk::enumerateInstanceExtensionProperties(nullptr,
                                                               &extensionPropertiesCount,
                                                               extensionProperties.data());

    // Enable extensions depending on what we require
    std::vector<const char*> extensions;

    auto ValidateAndAddExtension = [&extensions, &extensionProperties](const char* extensionName)
    {
        VEX_CHECK(SupportsExtension(extensionProperties, extensionName),
                  "Cannot create vk instance, unsupported extension: {}",
                  extensionName);
        extensions.push_back(extensionName);
    };

    const bool hasValidWindowHandle = !std::holds_alternative<std::monostate>(windowHandle.handle);
    // Some extensions are only needed if we have a valid window hande.
    if (hasValidWindowHandle)
    {
        // Required for any windowed application
        ValidateAndAddExtension(VK_KHR_SURFACE_EXTENSION_NAME);

        // Required for HDR swapchain handling
        ValidateAndAddExtension(VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME);

        // Platform-specific surface extensions
#if defined(VK_USE_PLATFORM_WIN32_KHR)
        ValidateAndAddExtension(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
        ValidateAndAddExtension(VK_KHR_XLIB_SURFACE_EXTENSION_NAME);
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
        ValidateAndAddExtension(VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME);
#endif
    }

    if (enableGPUDebugLayer)
    {
        // Required for both resource debug names and debug message callbacks
        ValidateAndAddExtension(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
    }

    static constexpr std::array enabledValidationFeature = {
        ::vk::ValidationFeatureEnableEXT::eGpuAssisted,
        ::vk::ValidationFeatureEnableEXT::eSynchronizationValidation,
    };

    ::vk::StructureChain instanceCreateInfoChain{ ::vk::InstanceCreateInfo{
                                                      .pApplicationInfo = &appInfo,
                                                      .enabledLayerCount = static_cast<u32>(layers.size()),
                                                      .ppEnabledLayerNames = layers.data(),
                                                      .enabledExtensionCount = static_cast<u32>(extensions.size()),
                                                      .ppEnabledExtensionNames = extensions.data(),
                                                  },
                                                  ::vk::ValidationFeaturesEXT{
                                                      .enabledValidationFeatureCount = enabledValidationFeature.size(),
                                                      .pEnabledValidationFeatures = enabledValidationFeature.data(),
                                                  } };

    if (!enableGPUBasedValidation)
    {
        instanceCreateInfoChain.unlink<::vk::ValidationFeaturesEXT>();
    }

    instance = VEX_VK_CHECK <<= ::vk::createInstanceUnique(instanceCreateInfoChain.get<::vk::InstanceCreateInfo>());
    GDispatcherLifetime.SetInstance(*instance);

    VEX_LOG(Info, "Created VK instance with layers:");
    for (auto layer : layers)
    {
        VEX_LOG(Info, "\t{}", layer);
    }

    VEX_LOG(Info, "Created VK instance with extensions:");
    for (auto instanceExtension : extensions)
    {
        VEX_LOG(Info, "\t{}", instanceExtension);
    }

    if (enableGPUDebugLayer)
    {
        ::vk::DebugUtilsMessengerCreateInfoEXT debugCreateInfo;
        using VkSeverity = ::vk::DebugUtilsMessageSeverityFlagBitsEXT;
        using VkMessageType = ::vk::DebugUtilsMessageTypeFlagBitsEXT;
        debugCreateInfo.messageSeverity =
            VkSeverity::eVerbose | VkSeverity::eInfo | VkSeverity::eWarning | VkSeverity::eError;
        debugCreateInfo.messageType =
            VkMessageType::eGeneral | VkMessageType::eValidation | VkMessageType::ePerformance;
        debugCreateInfo.pfnUserCallback = debugCallback;
        debugUtilsMessenger = VEX_VK_CHECK <<= instance->createDebugUtilsMessengerEXTUnique(debugCreateInfo);
    }

    // Only activate setting debug names if the debug layer is active. Otherwise Vulkan will error out.
    GEnableDebugName = enableGPUDebugLayer;

    if (hasValidWindowHandle)
    {
        InitWindow(windowHandle);
    }
}

VkRHI::~VkRHI() = default;

void VkRHI::InitWindow(const PlatformWindowHandle& platformWindowHandle)
{
    std::visit(
        Visitor{
#if defined(_WIN32)
            [this](const PlatformWindowHandle::WindowsHandle& windowHandle)
            {
                ::vk::Win32SurfaceCreateInfoKHR createInfo{
                    .hinstance = GetModuleHandle(nullptr),
                    .hwnd = windowHandle.window,
                };
                surface = VEX_VK_CHECK <<= instance->createWin32SurfaceKHRUnique(createInfo);
            },
#elif defined(__linux__)
            [this](const PlatformWindowHandle::X11Handle& windowHandle)
            {
                ::vk::XlibSurfaceCreateInfoKHR createInfo{
                    .dpy = windowHandle.display,
                    .window = windowHandle.window,
                };
                surface = VEX_VK_CHECK <<= instance->createXlibSurfaceKHRUnique(createInfo);
            },
            [this](const PlatformWindowHandle::WaylandHandle& windowHandle)
            {
                ::vk::WaylandSurfaceCreateInfoKHR createInfo{
                    .display = windowHandle.display,
                    .surface = windowHandle.window,
                };
                surface = VEX_VK_CHECK <<= instance->createWaylandSurfaceKHRUnique(createInfo);
            },
#endif
            [](auto&& args) {} },
        platformWindowHandle.handle);
}

::vk::Instance VkRHI::GetNativeInstance()
{
    return *instance;
}

void VkRHI::AddDependencyWait(std::vector<::vk::SemaphoreSubmitInfo>& waitSemaphores, SyncToken syncToken)
{
    auto& signalingFence = (*fences)[syncToken.queueType];

    // Avoid duplicate semaphore entries — keep highest value for this semaphore
    for (auto& existing : waitSemaphores)
    {
        if (existing.semaphore == *signalingFence.timelineSemaphore)
        {
            existing.value = std::max(existing.value, syncToken.value);
            return;
        }
    }

    waitSemaphores.push_back({ .semaphore = *signalingFence.timelineSemaphore,
                               .value = syncToken.value,
                               .stageMask = ::vk::PipelineStageFlagBits2::eAllCommands });
}

SyncToken VkRHI::SubmitToQueue(QueueType queueType,
                               Span<const ::vk::CommandBufferSubmitInfo> commandBuffers,
                               Span<const ::vk::SemaphoreSubmitInfo> waitSemaphores,
                               std::vector<::vk::SemaphoreSubmitInfo> signalSemaphores)
{
    auto& fence = (*fences)[queueType];
    auto& queue = queues[queueType];

    // Obtain signal value and increment for the next signal.
    u64 signalValue = fence.nextSignalValue++;

    ::vk::SemaphoreSubmitInfo signalInfo{ .semaphore = *fence.timelineSemaphore,
                                          .value = signalValue,
                                          .stageMask = ::vk::PipelineStageFlagBits2::eAllCommands };
    signalSemaphores.push_back(signalInfo);

    ::vk::SubmitInfo2 submitInfo = {
        .waitSemaphoreInfoCount = static_cast<u32>(waitSemaphores.size()),
        .pWaitSemaphoreInfos = waitSemaphores.data(),
        .commandBufferInfoCount = static_cast<u32>(commandBuffers.size()),
        .pCommandBufferInfos = commandBuffers.data(),
        .signalSemaphoreInfoCount = static_cast<u32>(signalSemaphores.size()),
        .pSignalSemaphoreInfos = signalSemaphores.data(),
    };

    VEX_VK_CHECK << queue.queue.submit2(submitInfo);

    return SyncToken{ queueType, signalValue };
}

VkRHI::DispatchRHILifetime::~DispatchRHILifetime()
{
    GDispatcherLifetime.SetInstance(nullptr);
}

NonNullPtr<VkGPUContext> VkRHI::GetGPUContext()
{
    if (!ctx)
    {
        ctx = std::make_unique<VkGPUContext>(*device, physDevice, *surface, queues[QueueType::Graphics]);
    }
    return NonNullPtr(*ctx);
}

} // namespace vex::vk

namespace vex
{

std::unique_ptr<RHI> CreateRHI(const PlatformWindowHandle& windowHandle,
                               bool enableGPUDebugLayer,
                               bool enableGPUBasedValidation)
{
    return std::make_unique<vk::VkRHI>(windowHandle, enableGPUDebugLayer, enableGPUBasedValidation);
}

std::vector<std::unique_ptr<RHIPhysicalDevice>> RHI::EnumeratePhysicalDevices()
{
    std::vector<std::unique_ptr<RHIPhysicalDevice>> physicalDevices;

    ::vk::Instance instance = vk::GDispatcherLifetime.GetInstance();

    std::vector<::vk::PhysicalDevice> vkPhysicalDevices = VEX_VK_CHECK <<= instance.enumeratePhysicalDevices();
    if (vkPhysicalDevices.empty())
    {
        VEX_LOG(Fatal, "No physical devices compatible with Vulkan were found!");
    }

    physicalDevices.reserve(vkPhysicalDevices.size());
    for (const ::vk::PhysicalDevice& dev : vkPhysicalDevices)
    {
        std::unique_ptr<vk::VkPhysicalDevice> newDevice = std::make_unique<vk::VkPhysicalDevice>(dev);
        if (newDevice->SupportsMinimalRequirements())
        {
            physicalDevices.push_back(std::move(newDevice));
        }
    }

    return physicalDevices;
}

void RHI::Init()
{
    auto& self = Impl();
    auto& physDevice = self.physDevice;
    auto& surface = self.surface;
    auto& device = self.device;
    auto& queues = self.queues;

    physDevice = GPhysicalDevice->physicalDevice;

    i32 graphicsQueueFamily = -1;
    i32 computeQueueFamily = -1;
    i32 copyQueueFamily = -1;

    std::vector<::vk::QueueFamilyProperties> queueFamilies = physDevice.getQueueFamilyProperties();
    u32 i = 0;
    for (const auto& property : queueFamilies)
    {
        bool presentSupported = surface && (VEX_VK_CHECK <<= physDevice.getSurfaceSupportKHR(i, *surface));

        if (graphicsQueueFamily == -1 && (!surface || (surface && presentSupported)) &&
            property.queueFlags & ::vk::QueueFlagBits::eGraphics)
        {
            graphicsQueueFamily = static_cast<i32>(i);
        }
        else if (computeQueueFamily == -1 && property.queueFlags & ::vk::QueueFlagBits::eCompute)
        {
            computeQueueFamily = static_cast<i32>(i);
        }
        else if (copyQueueFamily == -1 && property.queueFlags & ::vk::QueueFlagBits::eTransfer)
        {
            copyQueueFamily = static_cast<i32>(i);
        }

        ++i;
    }

    std::set uniqueQueueFamilies{ graphicsQueueFamily, computeQueueFamily, copyQueueFamily };
    uniqueQueueFamilies.erase(-1);

    float queuePriority = 1.0f;
    std::vector<::vk::DeviceQueueCreateInfo> queueCreateInfos;
    for (u32 queueFamily : uniqueQueueFamilies)
    {
        ::vk::DeviceQueueCreateInfo queueCreateInfo{
            .queueFamilyIndex = queueFamily,
            .queueCount = 1,
            .pQueuePriorities = &queuePriority,
        };
        queueCreateInfos.push_back(queueCreateInfo);
    }

    // Enumerate available extensions
    u32 extensionPropertiesCount;
    VEX_VK_CHECK << physDevice.enumerateDeviceExtensionProperties(nullptr, &extensionPropertiesCount, nullptr);
    std::vector<::vk::ExtensionProperties> extensionProperties(extensionPropertiesCount);
    VEX_VK_CHECK << physDevice.enumerateDeviceExtensionProperties(nullptr,
                                                                  &extensionPropertiesCount,
                                                                  extensionProperties.data());

    std::vector<const char*> extensions;
    auto ValidateAndAddExtension = [&extensions, &extensionProperties](const char* extensionName)
    {
        VEX_CHECK(vk::SupportsExtension(extensionProperties, extensionName),
                  "Cannot create vk device, unsupported extension: {}",
                  extensionName);
        extensions.push_back(extensionName);
    };

    if (surface)
    {
        ValidateAndAddExtension(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }

    ValidateAndAddExtension(VK_EXT_MUTABLE_DESCRIPTOR_TYPE_EXTENSION_NAME);
    ValidateAndAddExtension(VK_KHR_ROBUSTNESS_2_EXTENSION_NAME);
    ValidateAndAddExtension(VK_GOOGLE_USER_TYPE_EXTENSION_NAME);
    ValidateAndAddExtension(VK_KHR_FRAGMENT_SHADER_BARYCENTRIC_EXTENSION_NAME);
    ValidateAndAddExtension(VK_KHR_COMPUTE_SHADER_DERIVATIVES_EXTENSION_NAME);
    ValidateAndAddExtension(VK_GOOGLE_HLSL_FUNCTIONALITY1_EXTENSION_NAME);
    ValidateAndAddExtension(VK_KHR_UNIFIED_IMAGE_LAYOUTS_EXTENSION_NAME);
    ValidateAndAddExtension(VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME);

    if (GPhysicalDevice->IsFeatureSupported(Feature::RayTracing))
    {
        ValidateAndAddExtension(VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME);
        ValidateAndAddExtension(VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME);
        ValidateAndAddExtension(VK_KHR_RAY_TRACING_PIPELINE_EXTENSION_NAME);
        ValidateAndAddExtension(VK_KHR_RAY_QUERY_EXTENSION_NAME);
    }

    if (GPhysicalDevice->IsFeatureSupported(Feature::MeshShader))
    {
        ValidateAndAddExtension(VK_EXT_MESH_SHADER_EXTENSION_NAME);
    }

    auto physDeviceFeatures = physDevice.getFeatures();
    // Geometry shader being enabled forces SV_PrimitiveID to also be enabled!
    // Without this, the semantic doesn't work in pixel shaders.
    physDeviceFeatures.geometryShader = true;

    ::vk::StructureChain deviceCreateInfoChain{
        ::vk::DeviceCreateInfo{ .queueCreateInfoCount = static_cast<u32>(queueCreateInfos.size()),
                                .pQueueCreateInfos = queueCreateInfos.data(),
                                .enabledExtensionCount = static_cast<u32>(extensions.size()),
                                .ppEnabledExtensionNames = extensions.data(),
                                .pEnabledFeatures = &physDeviceFeatures },
        ::vk::PhysicalDeviceVulkan11Features{
            // Compatibility built-in shader variables for DX12: BaseInstance, BaseVertex and DrawIndex.
            // Required for certain HLSL/Slang SV_ intrinsics to work.
            .storageBuffer16BitAccess = true,
            .shaderDrawParameters = true,
        },
        ::vk::PhysicalDeviceVulkan12Features{
            .storageBuffer8BitAccess = true,
            .descriptorIndexing = true,
            .shaderSampledImageArrayNonUniformIndexing = true,
            .descriptorBindingUniformBufferUpdateAfterBind = true,
            .descriptorBindingSampledImageUpdateAfterBind = true,
            .descriptorBindingStorageImageUpdateAfterBind = true,
            .descriptorBindingStorageBufferUpdateAfterBind = true,
            .descriptorBindingPartiallyBound = true,
            .runtimeDescriptorArray = true,
            .scalarBlockLayout = true,
            .separateDepthStencilLayouts = true,
            .timelineSemaphore = true,
            .bufferDeviceAddress = true,
            .vulkanMemoryModel = true,
            .vulkanMemoryModelDeviceScope = true,
        },
        ::vk::PhysicalDeviceVulkan13Features{
            // Allows for the use of "discard" in shaders.
            .shaderDemoteToHelperInvocation = true,
            .synchronization2 = true,
            .dynamicRendering = true,
        },
        // Allows for null descriptors, robust access makes out of bounds accesses in shaders deterministic (return 0).
        // This better matches dx12 behavior.
        ::vk::PhysicalDeviceRobustness2FeaturesKHR{
            .robustBufferAccess2 = true,
            .robustImageAccess2 = true,
            .nullDescriptor = true,
        },
        // Allows for using derivatives in compute shaders.
        ::vk::PhysicalDeviceComputeShaderDerivativesFeaturesKHR{
            .computeDerivativeGroupQuads = true,
            .computeDerivativeGroupLinear = false,
        },
        ::vk::PhysicalDeviceCustomBorderColorFeaturesEXT{
            .customBorderColors = true,
            .customBorderColorWithoutFormat = true,
        },
        // Allows for the use of SV_Barycentrics in shaders.
        ::vk::PhysicalDeviceFragmentShaderBarycentricFeaturesKHR{
            .fragmentShaderBarycentric = true,
        },
        // Allows for mutable descriptors
        ::vk::PhysicalDeviceMutableDescriptorTypeFeaturesEXT{
            .mutableDescriptorType = true,
        },
        ::vk::PhysicalDeviceUnifiedImageLayoutsFeaturesKHR{
            .unifiedImageLayouts = true,
        },
        ::vk::PhysicalDeviceMeshShaderFeaturesEXT{
            .taskShader = true,
            .meshShader = true,
        },
        ::vk::PhysicalDeviceAccelerationStructureFeaturesKHR{
            .accelerationStructure = true,
            .descriptorBindingAccelerationStructureUpdateAfterBind = true,
        },
        ::vk::PhysicalDeviceRayTracingPipelineFeaturesKHR{ .rayTracingPipeline = true },
        ::vk::PhysicalDeviceRayQueryFeaturesKHR{ .rayQuery = true }
    };

    if (!GPhysicalDevice->IsFeatureSupported(Feature::RayTracing))
    {
        deviceCreateInfoChain.unlink<::vk::PhysicalDeviceRayTracingPipelineFeaturesKHR>();
        deviceCreateInfoChain.unlink<::vk::PhysicalDeviceRayQueryFeaturesKHR>();
        deviceCreateInfoChain.unlink<::vk::PhysicalDeviceAccelerationStructureFeaturesKHR>();
    }

    if (!GPhysicalDevice->IsFeatureSupported(Feature::MeshShader))
    {
        deviceCreateInfoChain.unlink<::vk::PhysicalDeviceMeshShaderFeaturesEXT>();
    }

    device = VEX_VK_CHECK <<= physDevice.createDeviceUnique(deviceCreateInfoChain.get<::vk::DeviceCreateInfo>());
    vk::GDispatcherLifetime.SetDevice(*device);

    VEX_LOG(Info, "Created VK device with extensions:");
    for (auto deviceExtension : extensions)
    {
        VEX_LOG(Info, "\t{}", deviceExtension);
    }

    if (graphicsQueueFamily != -1)
    {
        queues[QueueTypes::Graphics] = vk::VkCommandQueue{
            .type = QueueTypes::Graphics,
            .family = static_cast<u32>(graphicsQueueFamily),
            .queue = device->getQueue(graphicsQueueFamily, 0),
        };
        vk::SetDebugName(*device, device->getQueue(graphicsQueueFamily, 0), "Graphics Queue");
    }
    // When we have a surface we should have a graphics queue family
    else if (surface)
    {
        VEX_LOG(Fatal, "Unable to create graphics queue on device!");
    }

    if (computeQueueFamily != -1)
    {
        queues[QueueTypes::Compute] = vk::VkCommandQueue{
            .type = QueueTypes::Compute,
            .family = static_cast<u32>(computeQueueFamily),
            .queue = device->getQueue(computeQueueFamily, 0),
        };
        vk::SetDebugName(*device, device->getQueue(computeQueueFamily, 0), "Compute Queue");
    }

    if (copyQueueFamily != -1)
    {
        queues[QueueTypes::Copy] = vk::VkCommandQueue{
            .type = QueueTypes::Copy,
            .family = static_cast<u32>(copyQueueFamily),
            .queue = device->getQueue(copyQueueFamily, 0),
        };
        vk::SetDebugName(*device, device->getQueue(copyQueueFamily, 0), "Copy Queue");
    }

    self.fences = { vk::VkFence(*device), vk::VkFence(*device), vk::VkFence(*device) };

    self.PSOCache = VEX_VK_CHECK <<= device->createPipelineCacheUnique({});

    // Initializes values for the first time
    self.GetGPUContext();

    // Collect unique, valid queue family indices for concurrent resource sharing (eConcurrent SharedMode flag).
    for (i32 family : { graphicsQueueFamily, computeQueueFamily, copyQueueFamily })
    {
        if (family != -1)
        {
            u32 ufamily = static_cast<u32>(family);
            if (std::find(self.ctx->queueFamilyIndices.begin(), self.ctx->queueFamilyIndices.end(), ufamily) ==
                self.ctx->queueFamilyIndices.end())
            {
                self.ctx->queueFamilyIndices.push_back(ufamily);
            }
        }
    }
}

RHISwapChain RHI::CreateSwapChain(SwapChainDesc& desc, const PlatformWindow& platformWindow)
{
    return { Impl().GetGPUContext(), desc, platformWindow };
}

RHICommandPool RHI::CreateCommandPool()
{
    return { *this, Impl().GetGPUContext(), Impl().queues };
}

RHIGraphicsPipelineState RHI::CreateGraphicsPipelineState(std::string name, const GraphicsPSOKey& key)
{
    return { std::move(name), key, *Impl().device, *Impl().PSOCache };
}

RHIComputePipelineState RHI::CreateComputePipelineState(std::string name, const ComputePSOKey& key)
{
    return { std::move(name), key, *Impl().device, *Impl().PSOCache };
}

RHIRayTracingPipelineState RHI::CreateRayTracingPipelineState(std::string name, const RayTracingPSOKey& key)
{
    return { std::move(name), key, Impl().GetGPUContext(), *Impl().PSOCache };
}

RHIResourceLayout RHI::CreateResourceLayout(RHIDescriptorPool& descriptorPool)
{
    return { Impl().GetGPUContext(), descriptorPool };
}

std::unique_ptr<RHITexture> RHI::CreateTexture(RHIAllocator& allocator, const TextureDesc& desc)
{
    return std::make_unique<vk::VkTexture>(Impl().GetGPUContext(), allocator, TextureDesc(desc));
}

std::unique_ptr<RHIBuffer> RHI::CreateBuffer(RHIAllocator& allocator, const BufferDesc& desc)
{
    return std::make_unique<vk::VkBuffer>(Impl().GetGPUContext(), allocator, desc);
}

RHIDescriptorPool RHI::CreateDescriptorPool()
{
    return { Impl().GetGPUContext() };
}

RHIAllocator RHI::CreateAllocator()
{
    return { Impl().GetGPUContext() };
}

RHITimestampQueryPool RHI::CreateTimestampQueryPool(RHIAllocator& allocator)
{
    return { Impl().GetGPUContext(), *this, allocator };
}

std::unique_ptr<RHIAccelerationStructure> RHI::CreateAS(const AccelerationStructureDesc& desc)
{
    return std::make_unique<vk::VkAccelerationStructure>(Impl().GetGPUContext(), desc);
}

void RHI::WaitForTokenOnCPU(const SyncToken& syncToken)
{
    auto& fence = (*Impl().fences)[syncToken.queueType];
    fence.WaitOnCPU(syncToken.value);
}

bool RHI::IsTokenComplete(const SyncToken& syncToken) const
{
    auto& fence = (*Impl().fences)[syncToken.queueType];
    return fence.GetValue() >= syncToken.value;
}

void RHI::WaitForTokenOnGPU(QueueType waitingQueue, const SyncToken& waitFor)
{
    Impl().pendingWaits[waitingQueue].push_back(waitFor);
}

std::array<SyncToken, QueueTypes::Count> RHI::GetMostRecentSyncTokenPerQueue() const
{
    auto& self = Impl();
    auto& fences = self.fences;

    std::array<SyncToken, QueueTypes::Count> highestSyncTokens;

    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        highestSyncTokens[i] = { static_cast<QueueType>(i),
                                 ((*fences)[i].nextSignalValue != 0) * ((*fences)[i].nextSignalValue - 1) };
    }

    return highestSyncTokens;
}

std::vector<SyncToken> RHI::Submit(Span<const NonNullPtr<RHICommandList>> commandLists,
                                   Span<const SyncToken> dependencies)
{
    auto& self = Impl();
    auto& pendingWaits = self.pendingWaits;

    // Group by queue type
    std::array<std::vector<::vk::CommandBufferSubmitInfo>, QueueTypes::Count> commandListsPerQueue;
    for (NonNullPtr<RHICommandList> cmdList : commandLists)
    {
        commandListsPerQueue[cmdList->GetQueue()].push_back(
            ::vk::CommandBufferSubmitInfo{ .commandBuffer = cmdList->GetNativeCommandList() });
    }

    std::vector<SyncToken> syncTokens;
    syncTokens.reserve(QueueTypes::Count);

    // Submit each queue separately
    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        auto& cmdLists = commandListsPerQueue[i];
        if (cmdLists.empty())
            continue;

        QueueType queueType = static_cast<QueueType>(i);

        // Collect all waits for this queue
        std::vector<::vk::SemaphoreSubmitInfo> waitSemaphores;

        // Add explicit dependencies
        for (auto& dep : dependencies)
        {
            self.AddDependencyWait(waitSemaphores, dep);
        }

        // Add pending waits for this queue
        auto& pending = pendingWaits[i];
        for (auto& pendingWait : pending)
        {
            self.AddDependencyWait(waitSemaphores, pendingWait);
        }
        pending.clear();

        // Submit this queue's work
        SyncToken cmdListToken = self.SubmitToQueue(queueType, cmdLists, waitSemaphores);

        for (auto& cmdList : commandLists)
        {
            if (cmdList->GetQueue() == i)
            {
                cmdList->UpdateTimestampQueryTokens(cmdListToken);
            }
        }

        syncTokens.push_back(cmdListToken);
    }

    return syncTokens;
}

void RHI::FlushGPU()
{
    auto& self = Impl();
    auto& queues = self.queues;
    auto& fences = self.fences;
    auto& device = self.device;

    for (u8 i = 0; i < QueueTypes::Count; ++i)
    {
        QueueType queueType = static_cast<QueueType>(i);
        const auto& queue = queues[queueType];
        if (queue.type == QueueTypes::Invalid)
        {
            continue;
        }

        if (!queue.queue)
        {
            VEX_LOG(Warning, "VkQueue was invalid on flush, skipping flush operations on it");
            continue;
        }

        // We want to wait for the most recently queued up signal (aka nextSignalValue - 1).
        const auto& fence = (*fences)[queueType];
        const u64 waitValue = fence.nextSignalValue - 1;
        const ::vk::SemaphoreWaitInfo flushWaitInfo{
            .semaphoreCount = 1,
            .pSemaphores = &*fence.timelineSemaphore,
            .pValues = &waitValue,
        };
        VEX_VK_CHECK << device->waitSemaphores(&flushWaitInfo, std::numeric_limits<u64>::max());

        // Now wait for the semaphore itself to be done signaling.
        VEX_VK_CHECK << queue.queue.waitIdle();
    }
}

} // namespace vex
