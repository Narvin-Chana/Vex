# VexDX12.cmake - DX12 backend configuration
include(FetchContent)

set(PIX_VERSION 1.0.240308001)
set(PIX_MAX_VERSION 2)
FetchContent_Declare(winpixevent
    URL "https://www.nuget.org/api/v2/package/WinPixEventRuntime/${PIX_VERSION}"
    URL_HASH SHA256=726acc93d6968e2146261a1e415521747d50ad69894c2b42b5d0d4c29fd66ec4
    DOWNLOAD_NAME WinPixEventRuntime.zip
    FIND_PACKAGE_ARGS ${PIX_VERSION}...<${PIX_MAX_VERSION} CONFIG GLOBAL
)

set(D3D12_AGILITY_SDK_MIN_VERSION 1.620.2)
FetchContent_Declare(d3d12_agility_sdk
    URL "https://www.nuget.org/api/v2/package/Microsoft.Direct3D.D3D12/${D3D12_AGILITY_SDK_MIN_VERSION}"
    URL_HASH SHA256=70489669c2bbeaf318b62d72b0ac3e753d521387bfc848c9763791c4e920bfcc
    DOWNLOAD_NAME Microsoft.Direct3D.D3D12.zip
)
FetchContent_MakeAvailable(winpixevent d3d12_agility_sdk)
# Package version files may ignore the upper bound of the range.
if(winpixevent_VERSION AND winpixevent_VERSION VERSION_GREATER_EQUAL ${PIX_MAX_VERSION})
    message(FATAL_ERROR "Found winpixevent ${winpixevent_VERSION} in ${winpixevent_DIR}, Vex requires a version below ${PIX_MAX_VERSION}. "
        "Set CMAKE_DISABLE_FIND_PACKAGE_winpixevent=ON to use the version Vex pins instead.")
endif()

if(NOT TARGET Microsoft::WinPixEventRuntime)
    add_library(Microsoft::WinPixEventRuntime SHARED IMPORTED GLOBAL)
    set_target_properties(Microsoft::WinPixEventRuntime PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${winpixevent_SOURCE_DIR}/Include"
        IMPORTED_LOCATION "${winpixevent_SOURCE_DIR}/bin/x64/WinPixEventRuntime.dll"
        IMPORTED_IMPLIB "${winpixevent_SOURCE_DIR}/bin/x64/WinPixEventRuntime.lib"
    )
endif()

if(NOT TARGET D3D12AgilitySDK)
    # The version exported by the executable (D3D12SDKVersion) is the minor version of the NuGet package.
    file(STRINGS "${d3d12_agility_sdk_SOURCE_DIR}/Microsoft.Direct3D.D3D12.nuspec" D3D12_AGILITY_SDK_VERSION
        REGEX "<version>")
    if(NOT D3D12_AGILITY_SDK_VERSION MATCHES "<version>([0-9]+\\.([0-9]+)\\.[0-9.]+)</version>")
        message(FATAL_ERROR "Unable to read the D3D12 Agility SDK version from ${d3d12_agility_sdk_SOURCE_DIR}")
    endif()
    if(CMAKE_MATCH_1 VERSION_LESS D3D12_AGILITY_SDK_MIN_VERSION)
        message(FATAL_ERROR "The D3D12 Agility SDK in ${d3d12_agility_sdk_SOURCE_DIR} is ${CMAKE_MATCH_1}, "
            "Vex requires at least ${D3D12_AGILITY_SDK_MIN_VERSION}.")
    endif()

    set(D3D12_AGILITY_SDK_BIN_DIR "${d3d12_agility_sdk_SOURCE_DIR}/build/native/bin/x64")
    add_library(D3D12AgilitySDK INTERFACE IMPORTED GLOBAL)
    set_target_properties(D3D12AgilitySDK PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${d3d12_agility_sdk_SOURCE_DIR}/build/native/include"
    )
    # Read by vex_setup_runtime: the DLLs have to be deployed to a D3D12/ folder next to the executable, which also
    # has to export the SDK version.
    set_property(GLOBAL PROPERTY VEX_D3D12_AGILITY_SDK_VERSION ${CMAKE_MATCH_2})
    set_property(GLOBAL PROPERTY VEX_D3D12_AGILITY_SDK_DLLS
        "${D3D12_AGILITY_SDK_BIN_DIR}/D3D12Core.dll"
        "${D3D12_AGILITY_SDK_BIN_DIR}/d3d12SDKLayers.dll"
    )
endif()

