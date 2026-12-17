# VexVulkan.cmake - Vulkan backend configuration
include(FetchContent)

# 1.4.321 is the minimum version required due to the use of VK_KHR_unified_image_layouts which was added in that version.
# If you change this version, you should also update the version used in "cmake-multi-platform.yml".
set(VULKAN_MIN_VERSION 1.4.321)
find_package(Vulkan ${VULKAN_MIN_VERSION} REQUIRED)

set(SPIRV_REFLECT_VERSION 1.4.321.0)
FetchContent_Declare(spirv_reflect
    URL "https://github.com/KhronosGroup/SPIRV-Reflect/archive/refs/tags/vulkan-sdk-${SPIRV_REFLECT_VERSION}.tar.gz"
    URL_HASH SHA256=254ed36128e7abe8fb12ef804319d0790e059093c116e9fe55d4003880515f85
    SOURCE_SUBDIR "<invalid path>" # SPIRV-Reflect is meant to be embedded, only its sources are needed.
    FIND_PACKAGE_ARGS ${SPIRV_REFLECT_VERSION} NAMES unofficial-spirv-reflect CONFIG GLOBAL
)
FetchContent_MakeAvailable(spirv_reflect)

