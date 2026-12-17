add_library(VexShaderCompiler OBJECT
    RayTracingShaderKey.cpp
    Shader.cpp
    ShaderCompiler.cpp
)
if(VEX_ENABLE_DXC)
    target_sources(VexShaderCompiler PRIVATE
        Compiler/DXC/DXCCompiler.cpp
        Compiler/DXC/DXCReflection.cpp
    )
    list(APPEND COMPILER_LIBS Microsoft::DirectXShaderCompiler)
endif()
if(VEX_ENABLE_SLANG)
    target_sources(VexShaderCompiler PRIVATE Compiler/Slang/SlangCompiler.cpp)
    list(APPEND COMPILER_LIBS slang::slang)
endif()
if(VEX_ENABLE_VULKAN)
    if(TARGET unofficial::spirv-reflect)
        set(REFLECT_LIB unofficial::spirv-reflect)
    else()
        target_sources(VexShaderCompiler PRIVATE "${spirv_reflect_SOURCE_DIR}/spirv_reflect.c")
        target_include_directories(VexShaderCompiler PRIVATE "${spirv_reflect_SOURCE_DIR}")
    endif()
endif()

vex_setup_module(VexShaderCompiler
    MODULES VexRHI
    PUBLIC_LIBS ${COMPILER_LIBS}
    PRIVATE_LIBS ${REFLECT_LIB}
)

include(VexEmbedShaders)
