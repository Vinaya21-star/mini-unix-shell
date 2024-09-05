cmake_minimum_required(VERSION 3.20)
project(mini_unix_shell CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic)

option(ASAN "Address and undefined behaviour checks" OFF)
if(ASAN)
  # By default UBSan only prints; -fno-sanitize-recover makes a finding fail the test.
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -g)
  add_link_options(-fsanitize=address,undefined)
endif()

include(FetchContent)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.14.0)
FetchContent_MakeAvailable(googletest)

add_executable(minish src/main.cpp)

enable_testing()
include(GoogleTest)

add_executable(tests tests/main_test.cpp)
target_link_libraries(tests PRIVATE GTest::gtest_main)
gtest_discover_tests(tests)

add_test(NAME minish_starts COMMAND minish)
set_tests_properties(minish_starts PROPERTIES TIMEOUT 10)
