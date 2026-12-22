cmake_minimum_required(VERSION 4.2.2)
project(VexTestPackages LANGUAGES C CXX)

# Stands in for a package manager: installs Vex's dependencies, at the versions Vex pins, as CMake packages (with
# version files, and the target names vcpkg's ports use) into CMAKE_INSTALL_PREFIX. Also installs the sources of the
# dependencies Vex always builds itself (magic_enum, the D3D12 Agility SDK) under src/.
#
# Keep the versions in sync with cmake/VexDXC.cmake, VexSlang.cmake, VexDX12.cmake, VexVulkan.cmake and CMakeLists.txt.

if(NOT WIN32 AND NOT LINUX)
    message(FATAL_ERROR "Only the Windows and Linux packages are staged.")
endif()

include(FetchContent)
include(CMakePackageConfigHelpers)

# Writes and installs <package>-config.cmake (with the given content) and <package>-config-version.cmake.
function(install_package package version content)
    set(dir "${CMAKE_CURRENT_BINARY_DIR}/${package}")
    file(WRITE "${dir}/${package}-config.cmake"
        "get_filename_component(_prefix \"\${CMAKE_CURRENT_LIST_DIR}/../../..\" ABSOLUTE)\n${content}")
    write_basic_package_version_file("${dir}/${package}-config-version.cmake"
        VERSION ${version} COMPATIBILITY AnyNewerVersion)
    install(FILES "${dir}/${package}-config.cmake" "${dir}/${package}-config-version.cmake"
        DESTINATION "lib/cmake/${package}")
endfunction()

# directx-dxc
set(dxc_release "https://github.com/microsoft/DirectXShaderCompiler/releases/download/v1.10.2611")
if(WIN32)
    FetchContent_Declare(pkg_dxc
        URL "${dxc_release}/dxc_2026_11_26.zip"
        URL_HASH SHA256=c3a3a2ae487b80907671eb2b141749a875fe316f50de228d1bf20eb96374f113
    )
    FetchContent_MakeAvailable(pkg_dxc)
    install(DIRECTORY "${pkg_dxc_SOURCE_DIR}/inc/" DESTINATION include)
    install(FILES "${pkg_dxc_SOURCE_DIR}/bin/x64/dxcompiler.dll" "${pkg_dxc_SOURCE_DIR}/bin/x64/dxil.dll" DESTINATION bin)
    install(FILES "${pkg_dxc_SOURCE_DIR}/lib/x64/dxcompiler.lib" DESTINATION lib)
    set(dxc_properties "IMPORTED_LOCATION \"\${_prefix}/bin/dxcompiler.dll\" IMPORTED_IMPLIB \"\${_prefix}/lib/dxcompiler.lib\"")
else()
    FetchContent_Declare(pkg_dxc
        URL "${dxc_release}/linux_dxc_2026_11_25.x86_x64.tar.gz"
        URL_HASH SHA256=71ee050836a94a9086dd8dfae37c7aa82e7bec55743f4601c3c38d6fb648f005
    )
    FetchContent_MakeAvailable(pkg_dxc)
    install(DIRECTORY "${pkg_dxc_SOURCE_DIR}/include/" DESTINATION include)
    install(FILES "${pkg_dxc_SOURCE_DIR}/lib/libdxcompiler.so" "${pkg_dxc_SOURCE_DIR}/lib/libdxil.so" DESTINATION lib)
    set(dxc_properties "IMPORTED_LOCATION \"\${_prefix}/lib/libdxcompiler.so\"")
endif()
install_package(directx-dxc 1.10.2611 "
if(NOT TARGET Microsoft::DirectXShaderCompiler)
    add_library(Microsoft::DirectXShaderCompiler SHARED IMPORTED)
    set_target_properties(Microsoft::DirectXShaderCompiler PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES \"\${_prefix}/include\" ${dxc_properties})
endif()
")

# slang: the release is already a CMake package, installed as is.
set(slang_release "https://github.com/shader-slang/slang/releases/download/v2026.24.2/slang-2026.24.2")
if(WIN32)
    FetchContent_Declare(pkg_slang
        URL "${slang_release}-windows-x86_64.zip"
        URL_HASH SHA256=fb138ece3d9d67ecd34006a19cd08e60e089e3bbe2fab6949f6ae7f09bada757
    )
else()
    FetchContent_Declare(pkg_slang
        URL "${slang_release}-linux-x86_64.tar.gz"
        URL_HASH SHA256=3f44ec49175057f46ec4391d632c0ee32088e44c84b621694f744684cf39bafc
    )
endif()
FetchContent_MakeAvailable(pkg_slang)
install(DIRECTORY "${pkg_slang_SOURCE_DIR}/" DESTINATION . USE_SOURCE_PERMISSIONS)

# magic_enum: Vex builds it from source (FETCHCONTENT_SOURCE_DIR_MAGIC_ENUM).
FetchContent_Declare(pkg_magic_enum
    GIT_REPOSITORY https://github.com/Neargye/magic_enum.git
    GIT_TAG b233b96e49d371bad00300f59b5ba581100b8745
    SOURCE_SUBDIR "<invalid path>" # Only the sources are installed.
)
FetchContent_MakeAvailable(pkg_magic_enum)
install(DIRECTORY "${pkg_magic_enum_SOURCE_DIR}/" DESTINATION src/magic_enum PATTERN ".git" EXCLUDE)

# winpixevent
FetchContent_Declare(pkg_pix
    URL "https://www.nuget.org/api/v2/package/WinPixEventRuntime/1.0.240308001"
    URL_HASH SHA256=726acc93d6968e2146261a1e415521747d50ad69894c2b42b5d0d4c29fd66ec4
    DOWNLOAD_NAME WinPixEventRuntime.zip
)
FetchContent_MakeAvailable(pkg_pix)
install(DIRECTORY "${pkg_pix_SOURCE_DIR}/Include/" DESTINATION include)
install(FILES "${pkg_pix_SOURCE_DIR}/bin/x64/WinPixEventRuntime.dll" DESTINATION bin)
install(FILES "${pkg_pix_SOURCE_DIR}/bin/x64/WinPixEventRuntime.lib" DESTINATION lib)
install_package(winpixevent 1.0.240308001 "
if(NOT TARGET Microsoft::WinPixEventRuntime)
    add_library(Microsoft::WinPixEventRuntime SHARED IMPORTED)
    set_target_properties(Microsoft::WinPixEventRuntime PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES \"\${_prefix}/include\"
        IMPORTED_LOCATION \"\${_prefix}/bin/WinPixEventRuntime.dll\"
        IMPORTED_IMPLIB \"\${_prefix}/lib/WinPixEventRuntime.lib\")
endif()
")

# The Agility SDK has no CMake package, Vex takes it from FETCHCONTENT_SOURCE_DIR_D3D12_AGILITY_SDK.
FetchContent_Declare(pkg_agility
    URL "https://www.nuget.org/api/v2/package/Microsoft.Direct3D.D3D12/1.618.4"
    URL_HASH SHA256=e2049bccbc506a49e3f495c07ee1f97b05a1b833cf8b3db1cf93da56baf2ec53
    DOWNLOAD_NAME Microsoft.Direct3D.D3D12.zip
)
FetchContent_MakeAvailable(pkg_agility)
install(DIRECTORY "${pkg_agility_SOURCE_DIR}/" DESTINATION src/d3d12_agility_sdk)

# Upstream SPIRV-Reflect is a single source file, built here as a static library like vcpkg does.
FetchContent_Declare(pkg_spirv_reflect
    URL "https://github.com/KhronosGroup/SPIRV-Reflect/archive/refs/tags/vulkan-sdk-1.4.321.0.tar.gz"
    URL_HASH SHA256=254ed36128e7abe8fb12ef804319d0790e059093c116e9fe55d4003880515f85
    SOURCE_SUBDIR "<invalid path>" # Upstream's CMakeLists also builds its tools.
)
FetchContent_MakeAvailable(pkg_spirv_reflect)
add_library(spirv-reflect STATIC "${pkg_spirv_reflect_SOURCE_DIR}/spirv_reflect.c")
set_target_properties(spirv-reflect PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_include_directories(spirv-reflect PUBLIC
    "$<BUILD_INTERFACE:${pkg_spirv_reflect_SOURCE_DIR}>"
    "$<INSTALL_INTERFACE:include>"
)
install(TARGETS spirv-reflect EXPORT spirv-reflect ARCHIVE DESTINATION lib)
install(EXPORT spirv-reflect NAMESPACE unofficial:: FILE unofficial-spirv-reflect-targets.cmake
    DESTINATION lib/cmake/unofficial-spirv-reflect)
# spirv_reflect.h includes "./include/spirv/unified1/spirv.h", relative to itself.
install(FILES "${pkg_spirv_reflect_SOURCE_DIR}/spirv_reflect.h" DESTINATION include)
install(DIRECTORY "${pkg_spirv_reflect_SOURCE_DIR}/include" DESTINATION include)
install_package(unofficial-spirv-reflect 1.4.321.0
    "include(\"\${CMAKE_CURRENT_LIST_DIR}/unofficial-spirv-reflect-targets.cmake\")\n")
