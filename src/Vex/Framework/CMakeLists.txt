add_library(VexFramework OBJECT
    Bindings.cpp
    CommandContext.cpp
    CommandListPool.cpp
    Graphics.cpp
    PipelineStateCache.cpp
    PipelineStateKey.cpp
    ResourceBindingUtils.cpp
    ResourceReadbackContext.cpp
    TextureStateMap.cpp
    TimestampQueryPool.cpp
    Validation.cpp
)
vex_setup_module(VexFramework
    MODULES VexCore VexRHI
    INSTALL_EXCLUDE CommandListPool.h PipelineStateCache.h ResourceBindingUtils.h TimestampQueryPool.h
)
