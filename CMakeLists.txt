cmake_minimum_required(VERSION 3.16)
project(PageForgeLite LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_ASAN "Enable AddressSanitizer" ON)

add_library(pageforge_options INTERFACE)
if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(pageforge_options INTERFACE -Wall -Wextra -Wpedantic)
    if (ENABLE_ASAN AND UNIX)
        target_compile_options(pageforge_options INTERFACE -fsanitize=address -fno-omit-frame-pointer -g)
        target_link_options(pageforge_options INTERFACE -fsanitize=address)
    endif()
elseif (MSVC)
    target_compile_options(pageforge_options INTERFACE /W4)
endif()

add_library(pageforge_core STATIC
    src/trace_reader.cpp
    src/buffer_pool.cpp
    src/lru_policy.cpp
    src/clock_policy.cpp
    src/lru2_policy.cpp
    src/arc_policy.cpp
    src/sim_util.cpp
    src/ops_reader.cpp
    src/extendible_hash.cpp
    src/bplus_tree.cpp
)
target_include_directories(pageforge_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(pageforge_core PUBLIC pageforge_options)

add_executable(sim src/sim_main.cpp)
target_link_libraries(sim PRIVATE pageforge_core pageforge_options)

add_executable(index_sim src/index_sim_main.cpp)
target_link_libraries(index_sim PRIVATE pageforge_core pageforge_options)

enable_testing()
find_package(GTest QUIET)
if (NOT GTest_FOUND)
    include(FetchContent)
    set(_gtest_fetch_args URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip)
    # DOWNLOAD_EXTRACT_TIMESTAMP is only understood by CMake >= 3.24.
    if (CMAKE_VERSION VERSION_GREATER_EQUAL "3.24")
        list(APPEND _gtest_fetch_args DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    endif()
    FetchContent_Declare(googletest ${_gtest_fetch_args})
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

add_executable(pageforge_tests
    tests/part1_test.cpp
    tests/part2_test.cpp
    tests/part3_test.cpp
    tests/part4_test.cpp
)
target_link_libraries(pageforge_tests PRIVATE pageforge_core pageforge_options GTest::gtest_main)
target_compile_definitions(pageforge_tests PRIVATE
    PROJECT_SOURCE_DIR_PATH="${CMAKE_CURRENT_SOURCE_DIR}"
)

include(GoogleTest)
gtest_discover_tests(pageforge_tests)
