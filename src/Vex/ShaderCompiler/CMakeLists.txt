add_library(VexShaderCompiler OBJECT
        RayTracingShaderKey.cpp
        Shader.cpp
        ShaderCompiler.cpp
)
if (VEX_ENABLE_DXC)
    target_sources(VexShaderCompiler PRIVATE
            Compiler/DXC/DXCCompiler.cpp
            Compiler/DXC/DXCReflection.cpp
    )
    list(APPEND COMPILER_LIBS Microsoft::DirectXShaderCompiler)
endif ()
if (VEX_ENABLE_SLANG)
    target_sources(VexShaderCompiler PRIVATE Compiler/Slang/SlangCompiler.cpp)
    list(APPEND COMPILER_LIBS slang::slang)
endif ()
if (VEX_ENABLE_VULKAN)
    if (TARGET unofficial::spirv-reflect)
        set(REFLECT_LIB unofficial::spirv-reflect)
    else ()
        target_sources(VexShaderCompiler PRIVATE "${spirv_reflect_SOURCE_DIR}/spirv_reflect.c")
        target_include_directories(VexShaderCompiler PRIVATE "${spirv_reflect_SOURCE_DIR}")
    endif ()
endif ()

vex_setup_module(VexShaderCompiler
        MODULES VexCore
        PUBLIC_LIBS ${COMPILER_LIBS}
        PRIVATE_LIBS ${REFLECT_LIB}
)

include(VexEmbedShaders)

if (VEX_ENABLE_DXC AND VEX_ENABLE_DX12)
    # Used for DXC reflection, required so that the d3d12shader.h used matches the agility sdk.
    target_link_libraries(VexShaderCompiler PRIVATE D3D12AgilitySDK)
endif ()
