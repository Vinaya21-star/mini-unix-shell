#include "util.hpp"

#include <unistd.h>

#include <cerrno>
#include <cstdio>

void report_error(const std::string& what) {
  const int saved_errno = errno;  // building the message may change errno
  const std::string message = "minish: " + what;
  errno = saved_errno;
  std::perror(message.c_str());
}

void print_error(const std::string& message) {
  // If standard error itself is broken there is nowhere left to report it.
  write_all(STDERR_FILENO, "minish: " + message + "\n");
}

bool write_all(int fd, std::string_view text) {
  while (!text.empty()) {
    const ssize_t written = write(fd, text.data(), text.size());
    if (written < 0) {
      if (errno == EINTR) continue;
      return false;
    }
    text.remove_prefix(static_cast<std::size_t>(written));
  }
  return true;
}
