add_library(VexRHI OBJECT
    Bindings.cpp
    MappedMemory.cpp
    PipelineState.cpp
    RHIAccelerationStructure.cpp
    RHIAllocator.cpp
    RHIBuffer.cpp
    RHICommandList.cpp
    RHICommandPool.cpp
    RHIDescriptorPool.cpp
    RHIPhysicalDevice.cpp
    RHIResourceLayout.cpp
    RHIScopedGPUEvent.cpp
    RHITimestampQueryPool.cpp
)
if(VEX_ENABLE_DX12)
    target_sources(VexRHI PRIVATE
        DX12/DX12Debug.cpp
        DX12/DX12GraphicsPipeline.cpp
        DX12/DX12Sampler.cpp
        DX12/DX12ShaderTable.cpp
        DX12/DXGIFactory.cpp
        DX12/HRChecker.cpp
        DX12/RHI/DX12AccelerationStructure.cpp
        DX12/RHI/DX12Allocator.cpp
        DX12/RHI/DX12Barrier.cpp
        DX12/RHI/DX12Buffer.cpp
        DX12/RHI/DX12CommandList.cpp
        DX12/RHI/DX12CommandPool.cpp
        DX12/RHI/DX12DescriptorPool.cpp
        DX12/RHI/DX12Fence.cpp
        DX12/RHI/DX12PhysicalDevice.cpp
        DX12/RHI/DX12PipelineState.cpp
        DX12/RHI/DX12RHI.cpp
        DX12/RHI/DX12ResourceLayout.cpp
        DX12/RHI/DX12ScopedGPUEvent.cpp
        DX12/RHI/DX12SwapChain.cpp
        DX12/RHI/DX12Texture.cpp
        DX12/RHI/DX12TimestampQueryPool.cpp
    )
    set(VEX_UNUSED_BACKEND_DIR Vulkan)
    set(VEX_BACKEND_PUBLIC_LIBS D3D12AgilitySDK d3d12 dxgi dxguid)
    set(VEX_BACKEND_PRIVATE_LIBS Microsoft::WinPixEventRuntime)
elseif(VEX_ENABLE_VULKAN)
    target_sources(VexRHI PRIVATE
        Vulkan/RHI/VkAccelerationStructure.cpp
        Vulkan/RHI/VkAllocator.cpp
        Vulkan/RHI/VkBarrier.cpp
        Vulkan/RHI/VkBuffer.cpp
        Vulkan/RHI/VkCommandList.cpp
        Vulkan/RHI/VkCommandPool.cpp
        Vulkan/RHI/VkDescriptorPool.cpp
        Vulkan/RHI/VkDescriptorSet.cpp
        Vulkan/RHI/VkFence.cpp
        Vulkan/RHI/VkPhysicalDevice.cpp
        Vulkan/RHI/VkPipelineState.cpp
        Vulkan/RHI/VkRHI.cpp
        Vulkan/RHI/VkResourceLayout.cpp
        Vulkan/RHI/VkScopedGPUEvent.cpp
        Vulkan/RHI/VkShaderTable.cpp
        Vulkan/RHI/VkSwapChain.cpp
        Vulkan/RHI/VkTexture.cpp
        Vulkan/RHI/VkTimestampQueryPool.cpp
        Vulkan/VkDebug.cpp
        Vulkan/VkExtensions.cpp
        Vulkan/VkGraphicsPipeline.cpp
        Vulkan/VkSampler.cpp
    )
    set(VEX_UNUSED_BACKEND_DIR DX12)
    set(VEX_BACKEND_PUBLIC_LIBS Vulkan::Vulkan)
    # No private libraries: SPIRV-Reflect is only used by VexShaderCompiler.
    set(VEX_BACKEND_PRIVATE_LIBS)
endif()
vex_setup_module(VexRHI
    MODULES VexCore
    PUBLIC_LIBS ${VEX_BACKEND_PUBLIC_LIBS}
    PRIVATE_LIBS ${VEX_BACKEND_PRIVATE_LIBS}
    INSTALL_EXCLUDE ${VEX_UNUSED_BACKEND_DIR}
)

if(VEX_ENABLE_DX12)
    get_property(AGILITY_SDK_VERSION GLOBAL PROPERTY VEX_D3D12_AGILITY_SDK_VERSION)
    target_compile_definitions(VexRHI PRIVATE
        DIRECTX_AGILITY_SDK_VERSION=${AGILITY_SDK_VERSION}
        D3D12_AGILITY_SDK_ENABLED
    )
endif()
