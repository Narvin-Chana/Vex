# Run when building by the modules declared with vex_setup_module, see VexModule.cmake.
# Fails if a file of MODULE includes a header of a module which is not in ALLOWED_MODULES.
#
# VEX_SRC_DIR      Vex's src folder.
# MODULE           Module to check, eg: VexCore.
# MODULE_DIR       Folder of the module, eg: src/Vex/Core.
# ALLOWED_MODULES  Modules that MODULE can include headers from, separated by commas.
# STAMP            File written when the check succeeds.

string(REPLACE "," ";" ALLOWED_MODULES "${ALLOWED_MODULES}")
file(GLOB_RECURSE FILES "${MODULE_DIR}/*.h" "${MODULE_DIR}/*.hpp" "${MODULE_DIR}/*.cpp")

# A file belongs to the closest parent folder with a CMakeLists.txt, as modules can be nested (eg: Vex/RHI/DX12).
function(get_module OUT_MODULE FILE)
    cmake_path(GET FILE PARENT_PATH FOLDER)
    while(FOLDER AND NOT EXISTS "${VEX_SRC_DIR}/${FOLDER}/CMakeLists.txt")
        cmake_path(GET FOLDER PARENT_PATH FOLDER)
    endwhile()
    if(FOLDER)
        cmake_path(GET FOLDER FILENAME FOLDER)
        set(${OUT_MODULE} "Vex${FOLDER}" PARENT_SCOPE)
    else()
        set(${OUT_MODULE} "" PARENT_SCOPE)
    endif()
endfunction()

set(ERRORS "")
foreach(FILE IN LISTS FILES)
    cmake_path(RELATIVE_PATH FILE BASE_DIRECTORY "${VEX_SRC_DIR}" OUTPUT_VARIABLE RELATIVE_FILE)
    get_module(FILE_MODULE "${RELATIVE_FILE}")
    if(NOT FILE_MODULE STREQUAL MODULE)
        continue()
    endif()

    file(STRINGS "${FILE}" INCLUDES REGEX "^[ \t]*#[ \t]*include[ \t]*[<\"]([^>\"]*/|Vex\\.h)")
    foreach(INCLUDE IN LISTS INCLUDES)
        string(REGEX MATCH "[<\"]([^>\"]+)[>\"]" _ "${INCLUDE}")
        set(HEADER "${CMAKE_MATCH_1}")
        if(HEADER MATCHES "^\\.\\.?/")
            cmake_path(GET FILE PARENT_PATH PARENT_DIR)
            cmake_path(APPEND PARENT_DIR "${HEADER}" OUTPUT_VARIABLE HEADER)
            cmake_path(NORMAL_PATH HEADER)
            cmake_path(RELATIVE_PATH HEADER BASE_DIRECTORY "${VEX_SRC_DIR}")
        endif()
        if(HEADER STREQUAL "Vex.h")
            set(USED_MODULE VexFramework)
        else()
            get_module(USED_MODULE "${HEADER}")
        endif()
        if(NOT USED_MODULE OR USED_MODULE STREQUAL MODULE OR USED_MODULE IN_LIST ALLOWED_MODULES)
            continue()
        endif()

        # Find the line number, so that IDEs can link to the include.
        file(READ "${FILE}" CONTENT)
        string(FIND "${CONTENT}" "${INCLUDE}" POSITION)
        string(SUBSTRING "${CONTENT}" 0 ${POSITION} CONTENT)
        string(REGEX MATCHALL "\n" NEWLINES "${CONTENT}")
        list(LENGTH NEWLINES LINE)
        math(EXPR LINE "${LINE} + 1")
        string(APPEND ERRORS "${FILE}:${LINE}: error: ${MODULE} uses ${HEADER} without using module ${USED_MODULE}\n")
    endforeach()
endforeach()

if(ERRORS)
    string(STRIP "${ERRORS}" ERRORS)
    message(NOTICE "${ERRORS}")
    cmake_language(EXIT 1)
endif()
file(TOUCH "${STAMP}")
