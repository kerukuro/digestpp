cmake_minimum_required(VERSION 3.20)

project(filehasher VERSION 1.0.0
    DESCRIPTION "Cross-platform C++23 file hashing CLI example for digestpp"
    LANGUAGES CXX)

if(NOT TARGET digestpp::digestpp)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../../CMakeLists.txt")
        add_subdirectory(
            "${CMAKE_CURRENT_SOURCE_DIR}/../.."
            "${CMAKE_CURRENT_BINARY_DIR}/digestpp_build"
            EXCLUDE_FROM_ALL
        )
    else()
        find_package(digestpp 1.0.0 REQUIRED)
    endif()
endif()

add_library(filehasher_core OBJECT
    src/cli.cpp
    src/algorithms.cpp
    src/glob.cpp
    src/hasher_app.cpp
)

target_link_libraries(filehasher_core PUBLIC digestpp::digestpp)
target_compile_features(filehasher_core PUBLIC cxx_std_23)
set_target_properties(filehasher_core PROPERTIES
    CXX_STANDARD 23
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)

if(MSVC)
    target_compile_options(filehasher_core PUBLIC /W4 /utf-8 /permissive-)
else()
    target_compile_options(filehasher_core PUBLIC -Wall -Wextra -Wpedantic)
endif()

add_executable(filehasher src/main.cpp)
target_link_libraries(filehasher PRIVATE filehasher_core)
set_target_properties(filehasher PROPERTIES CXX_EXTENSIONS OFF)

if(CMAKE_PROJECT_NAME STREQUAL PROJECT_NAME)
    include(CTest)
endif()

if(BUILD_TESTING OR DIGESTPP_BUILD_TESTS)
    add_executable(filehasher_test tests/test_filehasher.cpp)
    target_link_libraries(filehasher_test PRIVATE filehasher_core)
    set_target_properties(filehasher_test PROPERTIES CXX_EXTENSIONS OFF)

    add_test(NAME filehasher_test COMMAND filehasher_test)

    add_test(NAME filehasher_cli_version COMMAND filehasher --version)
    set_tests_properties(filehasher_cli_version PROPERTIES
        PASS_REGULAR_EXPRESSION "filehasher 1\\.0\\.0"
    )

    add_test(NAME filehasher_cli_list COMMAND filehasher --list)
    set_tests_properties(filehasher_cli_list PROPERTIES
        PASS_REGULAR_EXPRESSION "whirlpool"
    )

    add_test(NAME filehasher_cli_missing_algo COMMAND filehasher)
    set_tests_properties(filehasher_cli_missing_algo PROPERTIES
        WILL_FAIL TRUE
    )
endif()
