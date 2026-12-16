cmake_minimum_required(VERSION 3.20)
project(MiniDB LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

# Storage library
add_library(minidb_storage src/storage/file.cpp src/storage/disk_manager.cpp)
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

add_executable(page_test tests/storage/page_test.cpp)
target_link_libraries(page_test PRIVATE minidb_storage GTest::gtest_main)
gtest_discover_tests(page_test)

add_executable(file_test tests/storage/file_test.cpp)
target_link_libraries(file_test PRIVATE minidb_storage GTest::gtest_main)
gtest_discover_tests(file_test)

add_executable(disk_manager_test tests/storage/disk_manager_test.cpp)
target_link_libraries(disk_manager_test PRIVATE minidb_storage GTest::gtest_main)
gtest_discover_tests(disk_manager_test)