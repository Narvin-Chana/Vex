add_library(VexFramework OBJECT
        Bindings.cpp
        CommandContext.cpp
        CommandListPool.cpp
        Graphics.cpp
        PipelineStateCache.cpp
        PipelineStateKey.cpp
        RenderingDesc.cpp
        Utility/AccessUtils.cpp
        Utility/ResourceBindingUtils.cpp
        ResourceHandles.cpp
        ResourceReadbackContext.cpp
        TimestampQueryPool.cpp
        Utility/UniqueResource.cpp
        Utility/Validation.cpp
        UploadPool.cpp
)
vex_setup_module(VexFramework
        MODULES VexCore VexRHI
)
