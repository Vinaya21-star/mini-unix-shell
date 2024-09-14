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

TEST(Run, ReturnsStatusOfLastCommand) {
  EXPECT_EQ(run_line("false | true"), 0);
  EXPECT_EQ(run_line("true | false"), 1);
  EXPECT_EQ(run_line("no-such-command-here | true"), 0);
  EXPECT_EQ(run_line("true | no-such-command-here"), 127);
}

TEST(Run, RunsCommandsAtTheSameTime) {
  // One after the other, the first command would fill the pipe and block.
  EXPECT_EQ(run_line("head -c 1000000 /dev/zero | cat | cmp -n 1000000 - "
                     "/dev/zero"),
            0);
}

TEST(Run, RetriesWaitAfterSignal) {
  InterruptingTimer timer;
  EXPECT_EQ(run_line("sleep 0.2"), 0);
  EXPECT_GT(timer.ticks, 0);
}

TEST(Run, LeavesNoZombies) {
  run_line("true");
  run_line("no-such-command-here");
  run_line("true | no-such-command-here | false");
  EXPECT_EQ(waitpid(-1, nullptr, WNOHANG), -1);
  EXPECT_EQ(errno, ECHILD);
}

}  // namespace
