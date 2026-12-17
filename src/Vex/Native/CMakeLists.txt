# Implements VexNative.h. It needs both the Framework and the selected backend.
if(VEX_ENABLE_DX12)
    set(VEX_NATIVE_BACKEND VexDX12)
else()
    set(VEX_NATIVE_BACKEND VexVulkan)
endif()

add_library(VexNative OBJECT
    VexNative.cpp
)
vex_setup_module(VexNative
    MODULES VexFramework ${VEX_NATIVE_BACKEND}
    # VexNative.h names the headers of both backends, behind the preprocessor which the include check does not evaluate.
    ALSO_ALLOW VexDX12 VexVulkan
)
