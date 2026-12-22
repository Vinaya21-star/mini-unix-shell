#include "executor.hpp"

#include <gtest/gtest.h>
#include <sys/wait.h>

#include <cerrno>

#include "interrupting_timer.hpp"

namespace {

int run(const std::vector<std::string>& args) {
  ShellState state;
  return run_command(args, state);
}

TEST(RunCommand, ReturnsExitStatus) {
  EXPECT_EQ(run({"true"}), 0);
  EXPECT_EQ(run({"false"}), 1);
}

TEST(RunCommand, PassesArguments) {
  EXPECT_EQ(run({"test", "a b", "=", "a b"}), 0);
}

TEST(RunCommand, UnknownCommandGives127) {
  EXPECT_EQ(run({"no-such-command-here"}), 127);
  EXPECT_EQ(run({""}), 127);
}

TEST(RunCommand, NonExecutableFileGives126) {
  EXPECT_EQ(run({"/etc/passwd"}), 126);
}

TEST(RunCommand, RetriesWaitAfterSignal) {
  InterruptingTimer timer;
  EXPECT_EQ(run({"sleep", "0.2"}), 0);
  EXPECT_GT(timer.ticks, 0);
}

TEST(RunCommand, LeavesNoZombies) {
  run({"true"});
  run({"no-such-command-here"});
  EXPECT_EQ(waitpid(-1, nullptr, WNOHANG), -1);
  EXPECT_EQ(errno, ECHILD);
}

}  // namespace
