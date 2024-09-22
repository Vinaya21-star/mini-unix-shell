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

# Everything except main() is a library, so the tests can call it directly.
add_library(shell_core STATIC
  src/builtins.cpp
  src/executor.cpp
  src/line_reader.cpp
  src/parser.cpp
  src/signals.cpp
  src/tokenizer.cpp
  src/util.cpp)
target_include_directories(shell_core PUBLIC include)

add_executable(minish src/main.cpp)
target_link_libraries(minish PRIVATE shell_core)

enable_testing()
include(GoogleTest)

add_executable(tests
  tests/builtins_test.cpp
  tests/executor_test.cpp
  tests/failure_test.cpp
  tests/line_reader_test.cpp
  tests/parser_test.cpp
  tests/tokenizer_test.cpp)
target_link_libraries(tests PRIVATE shell_core GTest::gtest_main)
# Sends fork() calls to __wrap_fork in failure_test.cpp, which can make one fail.
target_link_options(tests PRIVATE -Wl,--wrap=fork)
gtest_discover_tests(tests PROPERTIES TIMEOUT 30)

# End-to-end tests drive the finished program from outside.
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME shell_test
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/shell_test.py
          $<TARGET_FILE:minish>)
add_test(NAME terminal_test
  COMMAND Python3::Interpreter
          ${CMAKE_CURRENT_SOURCE_DIR}/tests/terminal_test.py
          $<TARGET_FILE:minish>)
add_test(NAME compare_with_sh
  COMMAND Python3::Interpreter
          ${CMAKE_CURRENT_SOURCE_DIR}/tests/compare_with_sh.py
          $<TARGET_FILE:minish>)
set_tests_properties(shell_test terminal_test compare_with_sh
  PROPERTIES TIMEOUT 60)
add_test(NAME leak_test
  COMMAND Python3::Interpreter ${CMAKE_CURRENT_SOURCE_DIR}/tests/leak_test.py
          $<TARGET_FILE:minish>)
set_tests_properties(leak_test PROPERTIES TIMEOUT 120)
