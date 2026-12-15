cmake_minimum_required(VERSION 3.20)
project(MiniDB LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(minidb src/main.cpp)
target_compile_options(minidb PRIVATE -Wall -Wextra -Wpedantic)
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
target_include_directories(page_test PRIVATE include)
target_link_libraries(page_test PRIVATE GTest::gtest_main)
gtest_discover_tests(page_test)