#include <fcntl.h>
#include <signal.h>
#include <unistd.h>

#include <optional>
#include <string>

#include "builtins.hpp"
#include "executor.hpp"
#include "line_reader.hpp"
#include "parser.hpp"
#include "signals.hpp"
#include "tokenizer.hpp"
#include "unique_fd.hpp"
#include "util.hpp"

namespace {

// If the parent closed descriptor 0, 1 or 2, the next pipe() or open() would
// reuse that number and get mixed up with standard input or output. open always
// takes the lowest free number, so this fills the gaps with /dev/null.
bool fill_standard_fds() {
  int fd;
  do {
    fd = open("/dev/null", O_RDWR);
    if (fd < 0) {
      report_error("/dev/null");
      return false;
    }
  } while (fd <= STDERR_FILENO);
  UniqueFd spare(fd);  // the first one above 2 isn't needed
  return true;
}

}  // namespace

int main() {
  if (!fill_standard_fds()) return 1;

  // No prompt when input comes from a file or pipe, so scripts get clean output.
  const bool interactive = isatty(STDIN_FILENO) == 1;

  // Ctrl-C sends SIGINT to every process in the terminal's foreground group: the
  // shell and the running commands. The shell ignores it, and each child turns
  // it back on.
  if (!set_signal(SIGINT, SIG_IGN)) return 1;

  // If the parent process ignored SIGCHLD, this shell would inherit that, and the
  // kernel would discard exit statuses before waitpid could read them.
  if (!set_signal(SIGCHLD, SIG_DFL)) return 1;

  ShellState state;

  while (!state.exit_requested) {
    if (interactive && !write_all(STDOUT_FILENO, "minish$ ")) {
      report_error("write");
    }
    const std::optional<std::string> line = read_line(STDIN_FILENO);
    if (!line) {
      // Ctrl-D leaves the cursor after the prompt; move the outer shell off it.
      if (interactive) write_all(STDOUT_FILENO, "\n");
      break;
    }

    try {
      state.last_status = run(parse(tokenize(*line)), state);
      // The terminal showed "^C" without a newline; start the prompt below it.
      if (interactive && state.last_status == 128 + SIGINT) {
        write_all(STDOUT_FILENO, "\n");
      }
    } catch (const SyntaxError& error) {
      print_error(std::string("syntax error: ") + error.what());
      state.last_status = 2;  // the status sh uses for this
    }
  }
  return state.last_status;
}
