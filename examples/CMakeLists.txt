include(FetchContent)

# Force glfw to use static lib
set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build shared libraries" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "Build the GLFW documentation" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "Build the GLFW test programs" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "Build the GLFW example programs" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "Generate installation target" FORCE)

# GLFW for windowing.
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    FIND_PACKAGE_ARGS 3.4 NAMES glfw3
)

if (LINUX)
    set(GLFW_BUILD_WAYLAND ON)
    set(GLFW_BUILD_X11 ON)
endif()
FetchContent_MakeAvailable(glfw)

# STB Image
message(STATUS "Fetching stb...")
FetchContent_Declare(
        stb
        GIT_REPOSITORY https://github.com/nothings/stb.git
        GIT_TAG f58f558c120e9b32c217290b80bad1a0729fbb2c
)
FetchContent_MakeAvailable(stb)

# ImGui for the ImGui example.
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.92.9b
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)
add_library(imguiLib STATIC
    "${imgui_SOURCE_DIR}/imgui.cpp"
    "${imgui_SOURCE_DIR}/imgui_demo.cpp"
    "${imgui_SOURCE_DIR}/imgui_draw.cpp"
    "${imgui_SOURCE_DIR}/imgui_tables.cpp"
    "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
)
# ImGui Backend files (specific to graphics APIs)
if(VEX_ENABLE_VULKAN)
    target_sources(imguiLib PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)
endif()

if(VEX_ENABLE_DX12)
    target_sources(imguiLib PRIVATE ${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp)
endif()

target_include_directories(imguiLib PUBLIC 
     ${imgui_SOURCE_DIR}
     ${imgui_SOURCE_DIR}/backends
)

# Link ImGui with its dependencies
target_link_libraries(imguiLib PUBLIC glfw Vex)
if (LINUX)
    # glfw may be an installed (imported) package, so the examples request the native Wayland API themselves.
    target_compile_definitions(imguiLib INTERFACE GLFW_EXPOSE_NATIVE_WAYLAND)
endif()

message(STATUS "Fetching RenderDoc...")
FetchContent_Declare(
        render_doc
        SOURCE_SUBDIR  "<invalid path>" # this forces FetchContent to pull but not configure the dependency
        GIT_REPOSITORY https://github.com/baldurk/renderdoc.git
        GIT_TAG        v1.41
)
FetchContent_MakeAvailable(render_doc)

set(RENDER_DOC_SOURCE_DIR ${render_doc_SOURCE_DIR})

set(EXAMPLES_COMMON_LIBS Vex imguiLib glfw)

set(WINDOWS_ONLY_EXAMPLES "pix_events")
set(DX12_ONLY_EXAMPLES "pix_events")

# Find all example directories
file(GLOB EXAMPLE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/*")

foreach(EXAMPLE_DIR ${EXAMPLE_DIRS})
  if(IS_DIRECTORY ${EXAMPLE_DIR})
    message(STATUS "Detected example: ${EXAMPLE_DIR}")

    # Get the example name from the directory name
    get_filename_component(EXAMPLE_NAME ${EXAMPLE_DIR} NAME)

    if (EXAMPLE_NAME IN_LIST WINDOWS_ONLY_EXAMPLES AND LINUX)
        continue()
    endif()

    if (EXAMPLE_NAME IN_LIST DX12_ONLY_EXAMPLES AND NOT VEX_ENABLE_DX12)
        continue()
    endif()

    project(${EXAMPLE_NAME} CXX)
    
    # Find the source files in the example dir
    file(GLOB EXAMPLE_SOURCES "${EXAMPLE_DIR}/*.cpp" "${EXAMPLE_DIR}/*.h")

    # Only create the example if there are source files.
    if (EXAMPLE_SOURCES)
        message(STATUS "Found files:")
        foreach(FILE ${EXAMPLE_SOURCES})
            # Show relative path from the include directory
            message(STATUS "  - ${FILE}")
        endforeach()
        
        add_executable(${EXAMPLE_NAME} ${EXAMPLE_SOURCES} "ExampleApplication.h" "ExampleApplication.cpp" "ExamplePaths.h" "GLFWIncludes.h")

        # Setup the runtime dependencies of Vex
        vex_setup_runtime(${EXAMPLE_NAME})

        if(EXAMPLE_NAME STREQUAL "pix_events")
            target_link_libraries(${EXAMPLE_NAME} PRIVATE Microsoft::WinPixEventRuntime)
        endif()

        if(EXAMPLE_NAME STREQUAL "render_doc")
            target_include_directories(${EXAMPLE_NAME} SYSTEM PRIVATE "${RENDER_DOC_SOURCE_DIR}/renderdoc/api/app")
        endif()

        # Link the example
        target_link_libraries(${EXAMPLE_NAME} PRIVATE ${EXAMPLES_COMMON_LIBS})
        target_include_directories(${EXAMPLE_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${EXAMPLE_DIR}" "${CMAKE_SOURCE_DIR}/src")
        target_include_directories(${EXAMPLE_NAME} SYSTEM PRIVATE "${stb_SOURCE_DIR}")
    endif()
  endif()
endforeach()
