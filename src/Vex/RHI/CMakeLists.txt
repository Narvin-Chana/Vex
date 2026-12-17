add_library(VexRHI OBJECT
        Buffer.cpp
        Formats.cpp
        MappedMemory.cpp
        PipelineState.cpp
        RHI.cpp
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
        ResourceCopy.cpp
        Texture.cpp
        RHIObject.h
)
vex_setup_module(VexRHI
        MODULES VexCore
)
