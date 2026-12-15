cmake_minimum_required(VERSION 3.25)

project(SYNTRA VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
endif()

option(SYNTRA_BUILD_TESTS "Build the test suite" ON)
option(SYNTRA_RTSAN "Build with clang RealtimeSanitizer (-fsanitize=realtime)" OFF)

find_program(CCACHE_PROGRAM ccache)
if(CCACHE_PROGRAM)
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
endif()

if(SYNTRA_RTSAN)
    add_compile_options(-fsanitize=realtime)
    add_link_options(-fsanitize=realtime)
endif()

include(cmake/Dependencies.cmake)
include(cmake/SyntraJuce.cmake)

add_subdirectory(src)

if(SYNTRA_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
