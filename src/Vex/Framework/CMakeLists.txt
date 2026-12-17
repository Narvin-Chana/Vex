add_library(VexFramework OBJECT
    Bindings.cpp
    CommandContext.cpp
    Graphics.cpp
    PipelineStateCache.cpp
    ResourceBindingUtils.cpp
    ResourceCleanup.cpp
    ResourceReadbackContext.cpp
    TextureStateMap.cpp
    Validation.cpp
)
vex_setup_module(VexFramework
    MODULES VexCore VexRHI
)
