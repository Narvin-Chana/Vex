include(FetchContent)


set(SLANG_VERSION 2026.24.2)
set(SLANG_MAX_VERSION 2027)
set(SLANG_RELEASE_URL "https://github.com/shader-slang/slang/releases/download/v${SLANG_VERSION}/slang-${SLANG_VERSION}")
if(WIN32)
    set(SLANG_URL "${SLANG_RELEASE_URL}-windows-x86_64.zip")
    set(SLANG_SHA256 fb138ece3d9d67ecd34006a19cd08e60e089e3bbe2fab6949f6ae7f09bada757)
elseif(LINUX)
    set(SLANG_URL "${SLANG_RELEASE_URL}-linux-x86_64.tar.gz")
    set(SLANG_SHA256 3f44ec49175057f46ec4391d632c0ee32088e44c84b621694f744684cf39bafc)
else()
    message(FATAL_ERROR "Unsupported platform for Slang binaries")
endif()

FetchContent_Declare(slang
    URL "${SLANG_URL}"
    URL_HASH SHA256=${SLANG_SHA256}
    FIND_PACKAGE_ARGS ${SLANG_VERSION}...<${SLANG_MAX_VERSION} CONFIG GLOBAL
)
FetchContent_MakeAvailable(slang)
# Package version files may ignore the upper bound of the range.
if(slang_VERSION AND slang_VERSION VERSION_GREATER_EQUAL ${SLANG_MAX_VERSION})
    message(FATAL_ERROR "Found slang ${slang_VERSION} in ${slang_DIR}, Vex requires a version below ${SLANG_MAX_VERSION}. "
        "Set CMAKE_DISABLE_FIND_PACKAGE_slang=ON to use the version Vex pins instead.")
endif()

# find_package() first looks in CMAKE_FIND_PACKAGE_REDIRECTS_DIR: point it at the downloaded release's own package.
if(NOT TARGET slang::slang)
    if(WIN32)
        set(SLANG_CONFIG_DIR "${slang_SOURCE_DIR}/cmake")
    else()
        set(SLANG_CONFIG_DIR "${slang_SOURCE_DIR}/lib/cmake/slang")
    endif()
    foreach(SLANG_CONFIG_FILE slangConfig slangConfigVersion)
        string(REPLACE "slangConfig" "slang-config" SLANG_REDIRECT_FILE ${SLANG_CONFIG_FILE})
        file(WRITE "${CMAKE_FIND_PACKAGE_REDIRECTS_DIR}/${SLANG_REDIRECT_FILE}.cmake"
            "include(\"${SLANG_CONFIG_DIR}/${SLANG_CONFIG_FILE}.cmake\")\n")
    endforeach()
    find_package(slang ${SLANG_VERSION} REQUIRED GLOBAL)
endif()

# Slang loads these modules at runtime, they are not link dependencies so vex_setup_runtime copies them explicitly.
set(SLANG_RUNTIME_TARGETS slang::slang-glslang slang::slang-glsl-module slang::slang-llvm)
# $<TARGET_RUNTIME_DLLS> is always empty on Linux, so the Slang library itself has to be copied explicitly too.
if(LINUX)
    list(APPEND SLANG_RUNTIME_TARGETS slang::slang)
endif()
foreach(SLANG_TARGET ${SLANG_RUNTIME_TARGETS})
    if(TARGET ${SLANG_TARGET})
        set_property(GLOBAL APPEND PROPERTY VEX_RUNTIME_FILES "$<TARGET_FILE:${SLANG_TARGET}>")
    endif()
endforeach()

