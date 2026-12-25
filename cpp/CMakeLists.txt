cmake_minimum_required(VERSION 3.25)
project(fjs VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(FJS_BUILD_TESTS "Build the GoogleTest suite" ON)
option(FJS_BUILD_BENCHMARKS "Build the Google Benchmark micro-benchmarks" OFF)
option(FJS_SANITIZE "Build with AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(FJS_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Threads REQUIRED)

# Warnings and sanitizers for this project's targets only.
add_library(fjs_options INTERFACE)
target_compile_options(fjs_options INTERFACE -Wall -Wextra -Wpedantic -Wshadow -Wconversion -Wsign-conversion
                                             -Wnon-virtual-dtor -Wold-style-cast -Woverloaded-virtual)
if(FJS_WARNINGS_AS_ERRORS)
  target_compile_options(fjs_options INTERFACE -Werror)
endif()
if(FJS_SANITIZE)
  target_compile_options(fjs_options INTERFACE -fsanitize=address,undefined -fno-omit-frame-pointer
                                               -fno-sanitize-recover=all)
  target_link_options(fjs_options INTERFACE -fsanitize=address,undefined)
endif()

add_library(fjs_lib src/instance.cpp src/solution.cpp src/dispatch.cpp src/state.cpp src/tabu.cpp src/report.cpp)
target_include_directories(fjs_lib PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(fjs_lib PUBLIC Threads::Threads PRIVATE fjs_options)

add_executable(fjs_solve apps/fjs_solve.cpp)
target_link_libraries(fjs_solve PRIVATE fjs_lib fjs_options)

set(FJS_INSTANCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../data/instances")

if(FJS_BUILD_TESTS)
  enable_testing()
  include(FetchContent)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.15.2
    GIT_SHALLOW TRUE
    SYSTEM)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(googletest)
  add_subdirectory(tests)
endif()

if(FJS_BUILD_BENCHMARKS)
  include(FetchContent)
  FetchContent_Declare(
    benchmark
    GIT_REPOSITORY https://github.com/google/benchmark.git
    GIT_TAG v1.9.1
    GIT_SHALLOW TRUE
    SYSTEM)
  set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
  set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(benchmark)
  add_executable(fjs_bench bench/bench_neighbourhood.cpp)
  target_link_libraries(fjs_bench PRIVATE fjs_lib fjs_options benchmark::benchmark)
  target_compile_definitions(fjs_bench PRIVATE FJS_INSTANCE_DIR="${FJS_INSTANCE_DIR}")
endif()
