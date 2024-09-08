#include "executor.hpp"

#include <gtest/gtest.h>
#include <sys/wait.h>

#include <cerrno>

#include "interrupting_timer.hpp"

namespace {

int run_line(const std::string& line) {
  ShellState state;
  return run(parse(tokenize(line)), state);
}

TEST(Run, ReturnsExitStatus) {
  EXPECT_EQ(run_line("true"), 0);
  EXPECT_EQ(run_line("false"), 1);
}

TEST(Run, PassesArguments) {
  EXPECT_EQ(run_line("test 'a b' = \"a b\""), 0);
}

TEST(Run, UnknownCommandGives127) {
  EXPECT_EQ(run_line("no-such-command-here"), 127);
  EXPECT_EQ(run_line("''"), 127);
}

TEST(Run, NonExecutableFileGives126) {
  EXPECT_EQ(run_line("/etc/passwd"), 126);
}

TEST(Run, RetriesWaitAfterSignal) {
  InterruptingTimer timer;
  EXPECT_EQ(run_line("sleep 0.2"), 0);
  EXPECT_GT(timer.ticks, 0);
}

TEST(Run, LeavesNoZombies) {
  run_line("true");
  run_line("no-such-command-here");
  EXPECT_EQ(waitpid(-1, nullptr, WNOHANG), -1);
  EXPECT_EQ(errno, ECHILD);
}

}  // namespace
