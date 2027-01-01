add_library(VexFramework OBJECT
    Bindings.cpp
    CommandContext.cpp
    CommandListPool.cpp
    Graphics.cpp
    PipelineStateCache.cpp
    PipelineStateKey.cpp
    ResourceBindingUtils.cpp
    ResourceHandles.cpp
    ResourceReadbackContext.cpp
    TextureStateMap.cpp
    TimestampQueryPool.cpp
    Utility/UniqueResource.cpp
    Validation.cpp
)
vex_setup_module(VexFramework
    MODULES VexCore VexRHI
)
