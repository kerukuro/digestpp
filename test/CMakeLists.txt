cmake_minimum_required(VERSION 3.15)
project(digestpp-test CXX)

if(NOT TARGET digestpp::digestpp)
    find_package(digestpp 1.0.0 REQUIRED)
endif()

include(CTest)

add_executable(examples examples.cc)
add_executable(digestpp_test test.cc)
add_executable(test_vectors test_vectors.cc)

target_link_libraries(examples PRIVATE digestpp::digestpp)
target_link_libraries(digestpp_test PRIVATE digestpp::digestpp)
target_link_libraries(test_vectors PRIVATE digestpp::digestpp)

if(BUILD_TESTING)
    add_test(NAME test COMMAND digestpp_test)
    add_test(
        NAME test_vectors
        COMMAND test_vectors
        WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
    )
endif()

