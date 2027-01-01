add_library(VexVulkan OBJECT
    VkAccelerationStructure.cpp
    VkAllocator.cpp
    VkBarrier.cpp
    VkBuffer.cpp
    VkCommandList.cpp
    VkCommandPool.cpp
    VkDebug.cpp
    VkDescriptorPool.cpp
    VkDescriptorSet.cpp
    VkExtensions.cpp
    VkFence.cpp
    VkGraphicsPipeline.cpp
    VkPhysicalDevice.cpp
    VkPipelineState.cpp
    VkRHI.cpp
    VkResourceLayout.cpp
    VkSampler.cpp
    VkScopedGPUEvent.cpp
    VkShaderTable.cpp
    VkSwapChain.cpp
    VkTexture.cpp
    VkTimestampQueryPool.cpp
)
vex_setup_module(VexVulkan
    MODULES VexRHI
    PUBLIC_LIBS Vulkan::Vulkan
)
