cmake_minimum_required(VERSION 3.20)
project(MiniDB LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

# Storage library
add_library(minidb_storage
  src/common/crc32c.cpp
  src/storage/page.cpp
  src/storage/file.cpp
  src/storage/disk_manager.cpp)
target_include_directories(minidb_storage PUBLIC include)

# CLI demo
add_executable(minidb src/main.cpp)
target_link_libraries(minidb PRIVATE minidb_storage)

# Tests
include(FetchContent)
FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.17.0
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

function(minidb_test name source)
  add_executable(${name} ${source})
  target_link_libraries(${name} PRIVATE minidb_storage GTest::gtest_main)
  gtest_discover_tests(${name})
endfunction()

minidb_test(crc32c_test tests/common/crc32c_test.cpp)
minidb_test(page_test tests/storage/page_test.cpp)
minidb_test(file_test tests/storage/file_test.cpp)
minidb_test(disk_manager_test tests/storage/disk_manager_test.cpp)
# Benchmarks (build with -DCMAKE_BUILD_TYPE=Release)
add_executable(storage_bench benchmarks/storage_bench.cpp)
target_link_libraries(storage_bench PRIVATE minidb_storage)
target_compile_definitions(storage_bench PRIVATE BENCH_BUILD_TYPE="${CMAKE_BUILD_TYPE}")