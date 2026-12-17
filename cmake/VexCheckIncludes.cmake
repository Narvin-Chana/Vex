# Run when building by the modules declared with vex_setup_module, see VexModule.cmake.
# Fails if a file of MODULE includes a header of a module which is not in ALLOWED_MODULES.
#
# VEX_SRC_DIR      Vex's src folder.
# MODULE           Module to check, eg: VexCore, whose files are in src/Vex/Core.
# ALLOWED_MODULES  Modules that MODULE can include headers from, separated by commas.
# STAMP            File written when the check succeeds.

string(REPLACE "," ";" ALLOWED_MODULES "${ALLOWED_MODULES}")
string(REGEX REPLACE "^Vex" "" FOLDER "${MODULE}")
file(GLOB_RECURSE FILES "${VEX_SRC_DIR}/Vex/${FOLDER}/*.h" "${VEX_SRC_DIR}/Vex/${FOLDER}/*.hpp"
    "${VEX_SRC_DIR}/Vex/${FOLDER}/*.cpp")

set(ERRORS "")
foreach(FILE IN LISTS FILES)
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
        elseif(HEADER MATCHES "^Vex/([^/]+)/")
            set(USED_MODULE "Vex${CMAKE_MATCH_1}")
        else()
            continue()
        endif()
        if(USED_MODULE STREQUAL MODULE OR USED_MODULE IN_LIST ALLOWED_MODULES)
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
