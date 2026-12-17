add_library(VexGraphics OBJECT
    CommandContext.cpp
    Graphics.cpp
    PipelineStateCache.cpp
    ResourceBindingUtils.cpp
    ResourceCleanup.cpp
    ResourceReadbackContext.cpp
    TextureStateMap.cpp
)
vex_setup_module(VexGraphics
    MODULES VexCore VexRHI
)
