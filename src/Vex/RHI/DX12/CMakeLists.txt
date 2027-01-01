add_library(VexDX12 OBJECT
        DX12AccelerationStructure.cpp
        DX12Allocator.cpp
        DX12Barrier.cpp
        DX12Buffer.cpp
        DX12BufferView.cpp
        DX12CommandList.cpp
        DX12Debug.cpp
        DX12DescriptorPool.cpp
        DX12Fence.cpp
        DX12GraphicsPipeline.cpp
        DX12PhysicalDevice.cpp
        DX12PipelineState.cpp
        DX12RHI.cpp
        DX12ResourceLayout.cpp
        DX12Sampler.cpp
        DX12ShaderTable.cpp
        DX12SwapChain.cpp
        DX12Texture.cpp
        DX12TextureView.cpp
        DX12TimestampQueryPool.cpp
        DXGIFactory.cpp
)
vex_setup_module(VexDX12
        MODULES VexRHI
        PUBLIC_LIBS D3D12AgilitySDK d3d12 dxgi dxguid
        PRIVATE_LIBS Microsoft::WinPixEventRuntime
)
