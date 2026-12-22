cmake_minimum_required(VERSION 4.2.2)
include(CMakePackageConfigHelpers)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
project(Vex VERSION 0.0.5 LANGUAGES CXX C)

# Store the root directory of Vex
set(VEX_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
# Make VEX_ROOT_DIR available to downstream projects that use this library
set(VEX_ROOT_DIR "${VEX_ROOT_DIR}" CACHE INTERNAL "Path to Vex's library root directory")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")

# Examples, tests and tools are used to develop Vex, they should not be used or included in projects that use Vex (to enable them modify your CMakePresets.json).
option(VEX_BUILD_EXAMPLES "Build the example programs" OFF)
option(VEX_BUILD_TESTS "Build Vex tests" OFF)
option(VEX_BUILD_TOOLS "Build Vex tools" OFF)

# Detect clang-cl (Clang frontend with MSVC ABI has no module scanning support)
# This is fixed in CMake 4.4.0.
# See https://gitlab.kitware.com/cmake/cmake/-/merge_requests/11875
if(CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC" AND CMAKE_VERSION VERSION_LESS "4.4")
    set(VEX_COMPILER_SUPPORTS_MODULES OFF)
    message(STATUS "Detected clang-cl: C++20 module scanning not supported, disabling modules. This will be fixed in CMake 4.4.0.")
else()
     set(VEX_COMPILER_SUPPORTS_MODULES ON)
endif()

# Side-note regarding CMake modules support, if you wish to use "import std;" in your project, you must set the CMAKE_EXPERIMENTAL_CXX_IMPORT_STD variable to the value indicated here:
# https://github.com/Kitware/CMake/blob/v4.4.0-rc2/Help/dev/experimental.rst
# This feature flag depends on your CMake version, so make sure to select the appropriate branch.
option(VEX_USE_MODULES "Determines whether to generate and export the Vex cpp20 module (experimental due to flaky compiler/build-system support)." OFF)

# Modules could be unsupported with the current compiler.
set(VEX_INTERNAL_USE_MODULES OFF)
if(VEX_COMPILER_SUPPORTS_MODULES AND VEX_USE_MODULES)
    set(VEX_INTERNAL_USE_MODULES ON)
endif()

# CMake Helpers
include(VexHelpers)

# Will correctly install our custom githook to run clang-format on staged files when committing
include(GitHooks)

set(VEX_ENABLE_SLANG_DEFAULT OFF)
if(VEX_BUILD_EXAMPLES OR VEX_BUILD_TESTS)
    set(VEX_ENABLE_SLANG_DEFAULT ON)
endif()

option(VEX_ENABLE_SHADER_COMPILER "Enables the possibility to use Vex's built-in ShaderCompiler." ON)
option(VEX_ENABLE_DXC "Enables the possibility to use the DXC shader compiler backend." ON)
option(VEX_ENABLE_SLANG "Enables the possibility to use the Slang shader compiler backend." ${VEX_ENABLE_SLANG_DEFAULT})

# Contains all logic to fetch and include shader compiler backends.

# =========================================
# Graphics Backend Selection
# =========================================
message(STATUS "Configuring graphics backend...")

# Define backend options
set(VEX_GRAPHICS_BACKEND "AUTO" CACHE STRING "Graphics backend to use (AUTO, DX12, VULKAN)")
set_property(CACHE VEX_GRAPHICS_BACKEND PROPERTY STRINGS "AUTO" "DX12" "VULKAN")

# Determine which backend to use
set(VEX_SELECTED_BACKEND "")

if(VEX_GRAPHICS_BACKEND STREQUAL "AUTO")
    # Auto-detect best available backend
    if(WIN32)
        set(VEX_SELECTED_BACKEND "DX12")
        message(STATUS "Auto-selected DirectX 12 backend for Windows")
    else()
        find_package(Vulkan 1.4 REQUIRED QUIET)
        if(Vulkan_FOUND)
            set(VEX_SELECTED_BACKEND "VULKAN")
            message(STATUS "Auto-selected Vulkan backend")
        else()
            message(FATAL_ERROR "No suitable graphics backend found. Vulkan SDK is required on non-Windows platforms.")
        endif()
    endif()
elseif(VEX_GRAPHICS_BACKEND STREQUAL "DX12")
    if(NOT WIN32)
        message(FATAL_ERROR "DirectX 12 backend is only available on Windows")
    endif()
    set(VEX_SELECTED_BACKEND "DX12")
    message(STATUS "Explicitly selected DirectX 12 backend")
elseif(VEX_GRAPHICS_BACKEND STREQUAL "VULKAN")
    find_package(Vulkan 1.4 REQUIRED QUIET)
    if(NOT Vulkan_FOUND)
        message(FATAL_ERROR "Vulkan SDK not found, cannot use Vulkan backend")
    endif()
    set(VEX_SELECTED_BACKEND "VULKAN")
    message(STATUS "Explicitly selected Vulkan backend")
else()
    message(FATAL_ERROR "Invalid VEX_GRAPHICS_BACKEND: ${VEX_GRAPHICS_BACKEND}. Must be AUTO, DX12, or VULKAN")
endif()

# Set backend flags
set(VEX_ENABLE_DX12 OFF CACHE INTERNAL "DirectX 12 backend enabled")
set(VEX_ENABLE_VULKAN OFF CACHE INTERNAL "Vulkan backend enabled")

if(VEX_SELECTED_BACKEND STREQUAL "DX12")
    set(VEX_ENABLE_DX12 ON CACHE INTERNAL "DirectX 12 backend enabled" FORCE)
elseif(VEX_SELECTED_BACKEND STREQUAL "VULKAN")
    set(VEX_ENABLE_VULKAN ON CACHE INTERNAL "Vulkan backend enabled" FORCE)
else()
    message(FATAL_ERROR "No graphics backend was selected, please check your configuration.")
endif()

message(STATUS "Selected graphics backend: ${VEX_SELECTED_BACKEND}")

# =========================================
# DEPENDENCIES FETCHING
# =========================================
# FetchContent looks for an installed package first when FIND_PACKAGE_ARGS is given (see the README's "Dependencies").
# The backend and shader compiler dependencies are declared in cmake/Vex*.cmake.
include(FetchContent)

# magic_enum is always built from source (its C++20 module is compiled into Vex) and installed alongside Vex.
# OVERRIDE_FIND_PACKAGE makes any find_package(magic_enum) in the build use this copy.
set(MAGIC_ENUM_OPT_INSTALL ON)
set(MAGIC_ENUM_OPT_INSTALL_PACKAGE_XML OFF)
FetchContent_Declare(
    magic_enum
    GIT_REPOSITORY https://github.com/Neargye/magic_enum.git
    GIT_TAG b233b96e49d371bad00300f59b5ba581100b8745 # Use hash to select the specific commit we require (C++20 module support).
    OVERRIDE_FIND_PACKAGE
)
FetchContent_MakeAvailable(magic_enum)
# =========================================

# =========================================
# BACKEND AND SHADER COMPILER DEPENDENCIES
# =========================================
# Included here and not in the modules: VexConfig.cmake needs some of the variables they set.
if(VEX_ENABLE_DX12)
    include(VexDX12)
elseif(VEX_ENABLE_VULKAN)
    include(VexVulkan)
endif()
if(VEX_ENABLE_SHADER_COMPILER AND VEX_ENABLE_DXC)
    include(VexDXC)
endif()
if(VEX_ENABLE_SHADER_COMPILER AND VEX_ENABLE_SLANG)
    include(VexSlang)
endif()

# =========================================
# LIBRARY
# =========================================
# Vex is the only library users see. It has no sources of its own: it is made of the modules below.
add_library(Vex STATIC)
add_library(Vex::Vex ALIAS Vex)
set_target_properties(Vex PROPERTIES LINKER_LANGUAGE CXX CXX_SCAN_FOR_MODULES ${VEX_INTERNAL_USE_MODULES})
target_compile_features(Vex PUBLIC cxx_std_23)
target_include_directories(Vex PUBLIC
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src>"
    "$<INSTALL_INTERFACE:include>"
)

include(VexModule)
add_subdirectory(src/Vex/Core)
add_subdirectory(src/Vex/RHI)
if(VEX_ENABLE_DX12)
    add_subdirectory(src/Vex/RHI/DX12)
elseif(VEX_ENABLE_VULKAN)
    add_subdirectory(src/Vex/RHI/Vulkan)
endif()
add_subdirectory(src/Vex/Framework)
add_subdirectory(src/Vex/Native)
if(VEX_ENABLE_SHADER_COMPILER)
    add_subdirectory(src/Vex/ShaderCompiler)
endif()

if(VEX_INTERNAL_USE_MODULES)
    target_sources(Vex PUBLIC
            FILE_SET CXX_MODULES
            BASE_DIRS
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${magic_enum_SOURCE_DIR}/module"
            FILES
            "src/Vex.cppm"
            "src/VexNative.cppm"
            "${magic_enum_SOURCE_DIR}/module/magic_enum.cppm"
    )
endif()

# =========================================
# INSTALLATION
# =========================================
# Installation rules
if(VEX_INTERNAL_USE_MODULES)
    set(VEX_INSTALL_MODULES FILE_SET CXX_MODULES DESTINATION modules)
endif()
install(TARGETS Vex
        EXPORT VexTargets
        ARCHIVE DESTINATION lib
        LIBRARY DESTINATION lib
        RUNTIME DESTINATION bin
        ${VEX_INSTALL_MODULES}
)

# The headers in src/Vex are installed by each module.
install(FILES src/Vex.h src/VexMacros.h DESTINATION include)

# Files used by vex_setup_runtime, VexConfig.cmake points VEX_ROOT_DIR at this directory.
install(DIRECTORY shaders DESTINATION share/Vex)
if(VEX_ENABLE_DX12)
    install(FILES src/Vex/RHI/DX12/DX12AgilitySDK.cpp DESTINATION share/Vex/src/Vex/RHI/DX12)
endif()

# Add the examples projects.
if(VEX_BUILD_EXAMPLES)
    message(STATUS "Building Vex examples...")
    add_subdirectory(examples)
endif()
# Add the tests project.
if (VEX_BUILD_TESTS)
    message(STATUS "Building Vex tests...")
    add_subdirectory(tests)
endif()
# Add the tools projects.
if (VEX_BUILD_TOOLS)
    message(STATUS "Building Vex tools...")
    add_subdirectory(tools/GenerateBuiltInShaders)
endif()

install(EXPORT VexTargets
    FILE VexTargets.cmake
    NAMESPACE Vex::
    DESTINATION lib/cmake/Vex
)

# Config file for find_package()
if(TARGET unofficial::spirv-reflect)
    set(VEX_SPIRV_REFLECT_FROM_PACKAGE ON)
else()
    set(VEX_SPIRV_REFLECT_FROM_PACKAGE OFF)
endif()
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/VexConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)
configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/VexConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/VexConfig.cmake"
    INSTALL_DESTINATION lib/cmake/Vex
)

# The dependency scripts are run again by VexConfig.cmake, to find or download the same dependencies.
set(VEX_CONFIG_FILES
    "${CMAKE_CURRENT_BINARY_DIR}/VexConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/VexConfigVersion.cmake"
    cmake/VexHelpers.cmake
)
if(VEX_ENABLE_DX12)
    list(APPEND VEX_CONFIG_FILES cmake/VexDX12.cmake)
endif()
if(VEX_ENABLE_SHADER_COMPILER AND VEX_ENABLE_DXC)
    list(APPEND VEX_CONFIG_FILES cmake/VexDXC.cmake)
endif()
if(VEX_ENABLE_SHADER_COMPILER AND VEX_ENABLE_SLANG)
    list(APPEND VEX_CONFIG_FILES cmake/VexSlang.cmake)
endif()
install(FILES ${VEX_CONFIG_FILES} DESTINATION lib/cmake/Vex)
