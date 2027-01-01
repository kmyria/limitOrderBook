cmake_minimum_required(VERSION 3.16)
project(mttg LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

# Shared compiler flags target
add_library(mttg_options INTERFACE)
if (CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(mttg_options INTERFACE -Wall -Wextra -Wpedantic -mavx2)
elseif (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
    target_compile_options(mttg_options INTERFACE /W4 /arch:AVX2)
endif()

option(ENABLE_ASAN "Enable AddressSanitizer and UBSan" OFF)

if(ENABLE_ASAN AND CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
    target_compile_options(mttg_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(mttg_options INTERFACE -fsanitize=address,undefined)
endif()

# Core library
add_library(mttg_core INTERFACE)
target_include_directories(mttg_core INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_include_directories(mttg_core SYSTEM INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/deps)
target_link_libraries(mttg_core INTERFACE mttg_options)

# Executables
add_executable(gateway
    src/server/server.cpp
    src/common/gateway.cpp
)
target_link_libraries(gateway PRIVATE mttg_core)

add_executable(client
    src/client/client.cpp
)
target_link_libraries(client PRIVATE mttg_core)

add_executable(benchmark
    src/bench/benchmark.cpp
)
target_link_libraries(benchmark PRIVATE mttg_core)


# Testing hook
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

