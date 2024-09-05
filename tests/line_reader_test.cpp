#include "line_reader.hpp"

#include <gtest/gtest.h>
#include <sys/wait.h>
#include <unistd.h>

#include "interrupting_timer.hpp"
#include "util.hpp"

namespace {

// Returns the read end of a pipe that holds `text` and is closed for writing.
int pipe_holding(const std::string& text) {
  int fds[2];
  EXPECT_EQ(pipe(fds), 0);
  EXPECT_TRUE(write_all(fds[1], text));
  close(fds[1]);
  return fds[0];
}

TEST(ReadLine, ReturnsEachLineThenEnd) {
  const int fd = pipe_holding("one\n\nthree\n");
  EXPECT_EQ(read_line(fd), "one");
  EXPECT_EQ(read_line(fd), "");
  EXPECT_EQ(read_line(fd), "three");
  EXPECT_EQ(read_line(fd), std::nullopt);
  close(fd);
}

TEST(ReadLine, ReturnsLastLineWithoutNewline) {
  const int fd = pipe_holding("no newline");
  EXPECT_EQ(read_line(fd), "no newline");
  EXPECT_EQ(read_line(fd), std::nullopt);
  close(fd);
}

TEST(ReadLine, LeavesLaterInputForOtherReaders) {
  const int fd = pipe_holding("first\nrest");
  EXPECT_EQ(read_line(fd), "first");
  char buffer[16];
  EXPECT_EQ(read(fd, buffer, sizeof buffer), 4);
  close(fd);
}

TEST(ReadLine, RetriesAfterSignal) {
  int fds[2];
  ASSERT_EQ(pipe(fds), 0);
  const pid_t writer = fork();
  ASSERT_GE(writer, 0);
  if (writer == 0) {
    usleep(200'000);
    _exit(write_all(fds[1], "late\n") ? 0 : 1);
  }
  InterruptingTimer timer;
  EXPECT_EQ(read_line(fds[0]), "late");
  EXPECT_GT(timer.ticks, 0);

  int status = 0;
  while (waitpid(writer, &status, 0) < 0 && errno == EINTR) {
  }
  EXPECT_EQ(status, 0);
  close(fds[0]);
  close(fds[1]);
}

TEST(ReadLine, ReportsReadErrorAndEnds) {
  testing::internal::CaptureStderr();
  EXPECT_EQ(read_line(-1), std::nullopt);
  EXPECT_NE(testing::internal::GetCapturedStderr().find("minish: read:"),
            std::string::npos);
}

}  // namespace
