include(FetchContent)


set(DXC_VERSION 1.10.2611)
set(DXC_MAX_VERSION 2)
set(DXC_RELEASE_URL "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v${DXC_VERSION}")
if(WIN32)
    set(DXC_URL "${DXC_RELEASE_URL}/dxc_2026_11_26.zip")
    set(DXC_SHA256 c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113)
elseif(LINUX)
    set(DXC_URL "${DXC_RELEASE_URL}/linux_dxc_2026_11_25.x86_x64.tar.gz")
    set(DXC_SHA256 71ee050836a94a9086dd8dfae37c7aa82e7bec55743f4601c3c38d6fb648f005)
else()
    message(FATAL_ERROR "Unsupported platform for DXC binaries")
endif()

FetchContent_Declare(dxc
    URL "${DXC_URL}"
    URL_HASH SHA256=${DXC_SHA256}
    FIND_PACKAGE_ARGS ${DXC_VERSION}...<${DXC_MAX_VERSION} NAMES directx-dxc CONFIG GLOBAL
)
FetchContent_MakeAvailable(dxc)
# Package version files may ignore the upper bound of the range.
if(dxc_VERSION AND dxc_VERSION VERSION_GREATER_EQUAL ${DXC_MAX_VERSION})
    message(FATAL_ERROR "Found dxc ${dxc_VERSION} in ${dxc_DIR}, Vex requires a version below ${DXC_MAX_VERSION}. "
        "Set CMAKE_DISABLE_FIND_PACKAGE_dxc=ON to use the version Vex pins instead.")
endif()

if(NOT TARGET Microsoft::DirectXShaderCompiler)
    add_library(Microsoft::DirectXShaderCompiler SHARED IMPORTED GLOBAL)
    if(WIN32)
        set_target_properties(Microsoft::DirectXShaderCompiler PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${dxc_SOURCE_DIR}/inc"
            IMPORTED_LOCATION "${dxc_SOURCE_DIR}/bin/x64/dxcompiler.dll"
            IMPORTED_IMPLIB "${dxc_SOURCE_DIR}/lib/x64/dxcompiler.lib"
        )
    else()
        set_target_properties(Microsoft::DirectXShaderCompiler PROPERTIES
            INTERFACE_INCLUDE_DIRECTORIES "${dxc_SOURCE_DIR}/include"
            IMPORTED_LOCATION "${dxc_SOURCE_DIR}/lib/libdxcompiler.so"
        )
    endif()
endif()

# $<TARGET_RUNTIME_DLLS> is always empty on Linux, so vex_setup_runtime copies the library explicitly.
if(LINUX)
    set_property(GLOBAL APPEND PROPERTY VEX_RUNTIME_FILES "$<TARGET_FILE:Microsoft::DirectXShaderCompiler>")
endif()
