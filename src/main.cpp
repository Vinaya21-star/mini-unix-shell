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
#include "util.hpp"

int main() {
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
