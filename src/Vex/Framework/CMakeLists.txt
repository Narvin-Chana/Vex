add_library(VexFramework OBJECT
    CommandContext.cpp
    Graphics.cpp
    PipelineStateCache.cpp
    ResourceBindingUtils.cpp
    ResourceCleanup.cpp
    ResourceReadbackContext.cpp
    TextureStateMap.cpp
)
vex_setup_module(VexFramework
    MODULES VexCore VexRHI
)
