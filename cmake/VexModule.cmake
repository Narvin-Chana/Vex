# vex_setup_module(<target>
#     [MODULES <target>...]
#     [PUBLIC_LIBS <library>...]
#     [PRIVATE_LIBS <library>...]
#     [INSTALL_EXCLUDE <folder>...]
#     [ALSO_ALLOW <module>...]
#     [NO_INSTALL]
# )
#
# Turns <target> into one of the modules Vex is built from. The target must be an OBJECT library, created with
# add_library() in the CMakeLists.txt of the module's folder. The folder is named after the target: the files of VexRHI
# are in src/Vex/RHI, and its headers are included as <Vex/RHI/...>. A module can be in the folder of another
# one: the files of VexDX12 are in src/Vex/RHI/DX12.
#
# Modules are an internal detail to separate vex into multiple independent projects.
# Users will only ever link with the Vex::Vex target.
#
# MODULES       Other Vex modules this one depends on. A module can only include headers from the modules listed here
#               and from the ones those depend on. Building fails otherwise (see VexCheckIncludes.cmake).
# PUBLIC_LIBS   External libraries that appear in this module's headers. Other modules and users of Vex get their
#               include paths, and link with them.
# PRIVATE_LIBS  External libraries only used in this module's .cpp files. Users of Vex link with them, but do not get
#               their include paths.
# INSTALL_EXCLUDE  Folders whose headers are not installed.
# ALSO_ALLOW    Modules whose headers can be included without depending on them.
# NO_INSTALL    The module's headers are not installed, the module installs the public ones itself.
function(vex_setup_module NAME)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "NO_INSTALL" "" "MODULES;PUBLIC_LIBS;PRIVATE_LIBS;INSTALL_EXCLUDE;ALSO_ALLOW")
    if(ARG_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR "vex_setup_module(${NAME}): unknown arguments: ${ARG_UNPARSED_ARGUMENTS}")
    endif()

    target_compile_features(${NAME} PUBLIC cxx_std_23)
    target_compile_definitions(${NAME} PRIVATE VEX_MODULES=0)
    set_target_properties(${NAME} PROPERTIES CXX_SCAN_FOR_MODULES OFF)
    target_include_directories(${NAME} PUBLIC "${PROJECT_SOURCE_DIR}/src")
    target_link_libraries(${NAME}
        PUBLIC ${ARG_MODULES} ${ARG_PUBLIC_LIBS}
        PRIVATE ${ARG_PRIVATE_LIBS}
    )

    target_link_libraries(Vex PRIVATE $<BUILD_LOCAL_INTERFACE:${NAME}>)
    target_link_libraries(Vex PUBLIC ${ARG_PUBLIC_LIBS} PRIVATE ${ARG_PRIVATE_LIBS})

    # Every module shares the same include folder, so check that they only use the modules they depend on.
    set(ALLOWED_MODULES ${ARG_MODULES})
    foreach(MODULE IN LISTS ARG_MODULES)
        get_target_property(MODULE_DEPENDENCIES ${MODULE} VEX_ALLOWED_MODULES)
        list(APPEND ALLOWED_MODULES ${MODULE_DEPENDENCIES})
    endforeach()
    list(APPEND ALLOWED_MODULES ${ARG_ALSO_ALLOW})
    list(REMOVE_DUPLICATES ALLOWED_MODULES)
    set_target_properties(${NAME} PROPERTIES VEX_ALLOWED_MODULES "${ALLOWED_MODULES}")
    list(JOIN ALLOWED_MODULES "," ALLOWED_MODULES)

    file(GLOB_RECURSE MODULE_FILES CONFIGURE_DEPENDS *.h *.hpp *.cpp)
    set(CHECK_STAMP "${CMAKE_CURRENT_BINARY_DIR}/${NAME}Includes.stamp")
    add_custom_command(OUTPUT "${CHECK_STAMP}"
        COMMAND ${CMAKE_COMMAND} -DVEX_SRC_DIR=${PROJECT_SOURCE_DIR}/src -DMODULE=${NAME}
            -DMODULE_DIR=${CMAKE_CURRENT_SOURCE_DIR} -DALLOWED_MODULES=${ALLOWED_MODULES} -DSTAMP=${CHECK_STAMP}
            -P "${PROJECT_SOURCE_DIR}/cmake/VexCheckIncludes.cmake"
        DEPENDS ${MODULE_FILES} "${PROJECT_SOURCE_DIR}/cmake/VexCheckIncludes.cmake"
        COMMENT "Checking the includes of ${NAME}"
        VERBATIM
    )
    add_custom_target(${NAME}CheckIncludes DEPENDS "${CHECK_STAMP}")
    add_dependencies(${NAME} ${NAME}CheckIncludes)

    if(ARG_NO_INSTALL)
        return()
    endif()

    list(TRANSFORM ARG_INSTALL_EXCLUDE REPLACE "(.+)" "PATTERN;\\1;EXCLUDE")
    file(RELATIVE_PATH FOLDER "${PROJECT_SOURCE_DIR}/src/Vex" "${CMAKE_CURRENT_SOURCE_DIR}")
    install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/" DESTINATION "include/Vex/${FOLDER}"
        FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp" ${ARG_INSTALL_EXCLUDE}
    )
endfunction()
