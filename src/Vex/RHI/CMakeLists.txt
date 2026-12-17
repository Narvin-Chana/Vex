add_library(VexRHI OBJECT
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
        RHIObject.h
)
vex_setup_module(VexRHI
        MODULES VexCore
        NO_INSTALL
)

# The RHI is internal, public headers only use its forward declarations.
install(FILES RHIFwd.h DESTINATION include/Vex/RHI)
