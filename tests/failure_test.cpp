// What happens when the system runs out of processes or descriptors halfway
// through starting a pipeline.

#include <gtest/gtest.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <chrono>
#include <filesystem>
#include <iterator>

#include "executor.hpp"

namespace {
int forks_until_failure = -1;  // negative: never fail
}

// The linker option --wrap=fork sends every fork() in this program here.
extern "C" pid_t __real_fork();
extern "C" pid_t __wrap_fork() {
  if (forks_until_failure == 0) {
    errno = EAGAIN;
    return -1;
  }
  if (forks_until_failure > 0) --forks_until_failure;
  return __real_fork();
}

namespace {

int run_line(const std::string& line) {
  ShellState state;
  return run(parse(tokenize(line)), state);
}

long open_fd_count() {
  // The iterator holds a descriptor too, but the same one in every call.
  return std::distance(std::filesystem::directory_iterator("/proc/self/fd"),
                       std::filesystem::directory_iterator());
}

void expect_no_children() {
  EXPECT_EQ(waitpid(-1, nullptr, WNOHANG), -1);
  EXPECT_EQ(errno, ECHILD);
}

TEST(Failure, ForkFailingPartwayStopsAndReapsTheRest) {
  const long fds_before = open_fd_count();
  const auto start = std::chrono::steady_clock::now();
  testing::internal::CaptureStderr();

  // Neither closed pipes nor the end of input stops sleep: it must be killed.
  forks_until_failure = 2;
  EXPECT_EQ(run_line("sleep 20 | sleep 20 | cat | cat"), 1);
  forks_until_failure = -1;

  EXPECT_NE(testing::internal::GetCapturedStderr().find("minish: fork:"),
            std::string::npos);
  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::seconds(10));
  EXPECT_EQ(open_fd_count(), fds_before);
  expect_no_children();
  EXPECT_EQ(run_line("true | true"), 0);
}

TEST(Failure, FirstForkFailing) {
  const long fds_before = open_fd_count();
  forks_until_failure = 0;
  EXPECT_EQ(run_line("true"), 1);
  EXPECT_EQ(run_line("true | true"), 1);
  forks_until_failure = -1;
  EXPECT_EQ(open_fd_count(), fds_before);
  expect_no_children();
}

TEST(Failure, PipeFailingPartwayClosesTheOthers) {
  const long fds_before = open_fd_count();
  rlimit old_limit{};
  ASSERT_EQ(getrlimit(RLIMIT_NOFILE, &old_limit), 0);
  rlimit low_limit = old_limit;
  low_limit.rlim_cur = 16;  // enough for a few pipes, not for nineteen
  ASSERT_EQ(setrlimit(RLIMIT_NOFILE, &low_limit), 0);

  testing::internal::CaptureStderr();
  std::string line = "true";
  for (int i = 0; i < 19; ++i) line += " | true";
  EXPECT_EQ(run_line(line), 1);
  const std::string errors = testing::internal::GetCapturedStderr();
  ASSERT_EQ(setrlimit(RLIMIT_NOFILE, &old_limit), 0);

  EXPECT_NE(errors.find("minish: pipe:"), std::string::npos);
  EXPECT_EQ(open_fd_count(), fds_before);
  expect_no_children();
  EXPECT_EQ(run_line("true | true"), 0);
}

}  // namespace
