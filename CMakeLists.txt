cmake_minimum_required(VERSION 3.15)

project(digestpp VERSION 1.0.0
    DESCRIPTION "C++11 header-only message digest library"
    HOMEPAGE_URL "https://github.com/kerukuro/digestpp"
    LANGUAGES CXX)

include(GNUInstallDirs)

add_library(digestpp INTERFACE)
add_library(digestpp::digestpp ALIAS digestpp)

set(VIRTUAL_INCLUDE_DIR "${CMAKE_CURRENT_BINARY_DIR}/_generated_include")
set(_digestpp_virtual_dir "${VIRTUAL_INCLUDE_DIR}/digestpp")
file(MAKE_DIRECTORY "${_digestpp_virtual_dir}")

set(_digestpp_link_ok TRUE)
foreach(_item IN ITEMS algorithm detail digestpp.hpp hasher.hpp)
    set(_src "${CMAKE_CURRENT_SOURCE_DIR}/${_item}")
    set(_dst "${_digestpp_virtual_dir}/${_item}")
    set(_needs_link TRUE)
    if(IS_SYMLINK "${_dst}")
        file(READ_SYMLINK "${_dst}" _existing_target)
        if(_existing_target STREQUAL _src)
            set(_needs_link FALSE)
        else()
            file(REMOVE "${_dst}")
        endif()
    elseif(EXISTS "${_dst}")
        file(REMOVE_RECURSE "${_dst}")
    endif()
    if(_needs_link)
        file(CREATE_LINK "${_src}" "${_dst}" SYMBOLIC RESULT _link_res)
        if(NOT _link_res EQUAL 0)
            set(_digestpp_link_ok FALSE)
            break()
        endif()
    endif()
endforeach()

if(NOT _digestpp_link_ok)
    file(REMOVE_RECURSE "${_digestpp_virtual_dir}")
    file(MAKE_DIRECTORY "${_digestpp_virtual_dir}")
    file(GLOB_RECURSE _digestpp_headers CONFIGURE_DEPENDS
        RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
        "${CMAKE_CURRENT_SOURCE_DIR}/digestpp.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/hasher.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/algorithm/*.hpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/detail/*.hpp"
    )
    set(_digestpp_generated_headers "")
    foreach(_hdr IN LISTS _digestpp_headers)
        set(_src "${CMAKE_CURRENT_SOURCE_DIR}/${_hdr}")
        set(_dst "${_digestpp_virtual_dir}/${_hdr}")
        get_filename_component(_dst_dir "${_dst}" DIRECTORY)
        add_custom_command(
            OUTPUT "${_dst}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${_dst_dir}"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${_src}" "${_dst}"
            DEPENDS "${_src}"
            VERBATIM
        )
        list(APPEND _digestpp_generated_headers "${_dst}")
    endforeach()
    add_custom_target(digestpp_headers DEPENDS ${_digestpp_generated_headers})
    add_dependencies(digestpp digestpp_headers)
endif()

target_include_directories(digestpp INTERFACE
    $<BUILD_INTERFACE:${VIRTUAL_INCLUDE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_compile_features(digestpp INTERFACE cxx_std_11)

install(
    DIRECTORY algorithm detail
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/digestpp"
)
install(
    FILES digestpp.hpp hasher.hpp
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/digestpp"
)

install(TARGETS digestpp EXPORT digestppTargets)

install(EXPORT digestppTargets
    FILE digestppTargets.cmake
    NAMESPACE digestpp::
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}"
)

export(TARGETS digestpp
    FILE "${PROJECT_BINARY_DIR}/digestppTargets.cmake"
    NAMESPACE digestpp::
)

include(CMakePackageConfigHelpers)

set(CONFIG_TEMPLATE_FILE "${CMAKE_CURRENT_SOURCE_DIR}/cmake/${PROJECT_NAME}Config.cmake.in")
if(NOT EXISTS "${CONFIG_TEMPLATE_FILE}")
    file(WRITE "${CONFIG_TEMPLATE_FILE}"
        "@PACKAGE_INIT@\n"
        "if(NOT TARGET digestpp::digestpp)\n"
        "  include(\"\${CMAKE_CURRENT_LIST_DIR}/digestppTargets.cmake\")\n"
        "endif()\n"
    )
endif()

configure_package_config_file(
    "${CONFIG_TEMPLATE_FILE}"
    "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}"
)

write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY AnyNewerVersion
)

install(
    FILES
        "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
        "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
    DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}"
)

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    set(DIGESTPP_IS_TOP_LEVEL ON)
    include(CTest)
else()
    set(DIGESTPP_IS_TOP_LEVEL OFF)
endif()

option(DIGESTPP_BUILD_TESTS "Build digestpp tests" ${DIGESTPP_IS_TOP_LEVEL})

if(DIGESTPP_BUILD_TESTS AND (NOT DIGESTPP_IS_TOP_LEVEL OR BUILD_TESTING))
    if(NOT DIGESTPP_IS_TOP_LEVEL)
        enable_testing()
    endif()
    add_subdirectory(test)
endif()

option(DIGESTPP_BUILD_EXAMPLES "Build digestpp examples (requires C++23)" OFF)

if(DIGESTPP_BUILD_EXAMPLES)
    add_subdirectory(examples/filehasher)
endif()

