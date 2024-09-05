#include "builtins.hpp"

#include <gtest/gtest.h>
#include <unistd.h>

#include <cstdlib>
#include <filesystem>

namespace {

int run(const std::vector<std::string>& args, ShellState& state) {
  return run_builtin(args, STDOUT_FILENO, state);
}

TEST(Builtins, KnowsItsNames) {
  EXPECT_TRUE(is_builtin("cd"));
  EXPECT_TRUE(is_builtin("pwd"));
  EXPECT_TRUE(is_builtin("exit"));
  EXPECT_FALSE(is_builtin("ls"));
  EXPECT_FALSE(is_builtin(""));
}

TEST(Cd, ChangesFolder) {
  ShellState state;
  EXPECT_EQ(run({"cd", "/"}, state), 0);
  EXPECT_EQ(std::filesystem::current_path(), "/");
}

TEST(Cd, FailsWithoutMoving) {
  const auto before = std::filesystem::current_path();
  ShellState state;
  EXPECT_EQ(run({"cd", "/no/such/folder"}, state), 1);
  EXPECT_EQ(run({"cd", "/", "/usr"}, state), 1);
  EXPECT_EQ(std::filesystem::current_path(), before);
}

TEST(Cd, FailsWhenHomeIsNotSet) {
  // ctest runs each test in its own process, so this doesn't affect the others.
  unsetenv("HOME");
  ShellState state;
  EXPECT_EQ(run({"cd"}, state), 1);
}

TEST(Pwd, ReportsFailedWrite) {
  ShellState state;
  EXPECT_EQ(run_builtin({"pwd"}, -1, state), 1);
}

TEST(Exit, UsesLastStatusByDefault) {
  ShellState state;
  state.last_status = 3;
  EXPECT_EQ(run({"exit"}, state), 3);
  EXPECT_TRUE(state.exit_requested);
}

TEST(Exit, UsesGivenStatus) {
  ShellState state;
  EXPECT_EQ(run({"exit", "7"}, state), 7);
  EXPECT_EQ(run({"exit", "256"}, state), 0);
  EXPECT_EQ(run({"exit", "-1"}, state), 255);
}

TEST(Exit, RejectsBadStatusButStillExits) {
  ShellState state;
  EXPECT_EQ(run({"exit", "7x"}, state), 2);
  EXPECT_TRUE(state.exit_requested);
}

TEST(Exit, StaysOpenWithTooManyArguments) {
  ShellState state;
  EXPECT_EQ(run({"exit", "1", "2"}, state), 1);
  EXPECT_FALSE(state.exit_requested);
}

}  // namespace
