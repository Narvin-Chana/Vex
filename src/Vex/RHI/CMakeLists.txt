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
vex_setup_module(VexRHI
        MODULES VexCore
)
