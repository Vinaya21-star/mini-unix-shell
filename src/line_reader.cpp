#include "line_reader.hpp"

#include <unistd.h>

#include <cerrno>

#include "util.hpp"

// One byte per read is slow but needed: commands inherit this same input. In
// `printf 'cat\nhello\n' | minish`, a buffered reader would swallow "hello"
// before `cat` could read it.
std::optional<std::string> read_line(int fd) {
  std::string line;
  while (true) {
    char c;
    const ssize_t count = read(fd, &c, 1);
    if (count < 0) {
      if (errno == EINTR) continue;
      report_error("read");
      return std::nullopt;
    }
    if (count == 0) {
      if (line.empty()) return std::nullopt;
      return line;
    }
    if (c == '\n') return line;
    line.push_back(c);
  }
}
