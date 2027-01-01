add_library(VexCore OBJECT
        Buffer.cpp
        Formats.cpp
        Logger.cpp
        MappedMemory.cpp
        MemoryAllocation.cpp
        ResourceCopy.cpp
        Texture.cpp
        Utility/Hash.cpp
        Utility/SHA1.cpp
)
if (WIN32)
    target_sources(VexCore PRIVATE Platform/Windows/HRChecker.cpp)
endif ()
vex_setup_module(VexCore
        PUBLIC_LIBS magic_enum::magic_enum
)

# Every module links VexCore, so these reach all of them. Vex repeats them for its users.
foreach (target VexCore Vex)
    target_compile_definitions(${target} PUBLIC
            $<$<CONFIG:Debug>:VEX_DEBUG=1 VEX_DEVELOPMENT=0 VEX_SHIPPING=0>
            $<$<CONFIG:RelWithDebInfo>:VEX_DEBUG=0 VEX_DEVELOPMENT=1 VEX_SHIPPING=0>
            $<$<CONFIG:Release>:VEX_DEBUG=0 VEX_DEVELOPMENT=0 VEX_SHIPPING=1>
            VEX_DX12=$<BOOL:${VEX_ENABLE_DX12}>
            VEX_VULKAN=$<BOOL:${VEX_ENABLE_VULKAN}>
            VEX_SHADER_COMPILER=$<BOOL:${VEX_ENABLE_SHADER_COMPILER}>
            VEX_DXC=$<BOOL:${VEX_ENABLE_DXC}>
            VEX_SLANG=$<BOOL:${VEX_ENABLE_SLANG}>
            $<$<PLATFORM_ID:Windows>:NOMINMAX>
            $<$<PLATFORM_ID:Windows>:WIN32_LEAN_AND_MEAN>
            $<$<PLATFORM_ID:Windows>:_CRT_SECURE_NO_WARNINGS>
    )
endforeach ()

# Only Vex owns the magic_enum module: users of Vex import it, while its modules include the header, see VexModule.cmake.
target_compile_definitions(Vex PUBLIC VEX_MODULES=$<BOOL:${VEX_INTERNAL_USE_MODULES}>)
