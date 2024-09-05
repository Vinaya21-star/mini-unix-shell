#include <unistd.h>

#include <optional>
#include <sstream>
#include <string>
#include <vector>

#include "builtins.hpp"
#include "executor.hpp"
#include "line_reader.hpp"
#include "util.hpp"

namespace {

std::vector<std::string> split_on_spaces(const std::string& line) {
  std::istringstream stream(line);
  std::vector<std::string> words;
  std::string word;
  while (stream >> word) words.push_back(word);
  return words;
}

}  // namespace

int main() {
  // No prompt when input comes from a file or pipe, so scripts get clean output.
  const bool interactive = isatty(STDIN_FILENO) == 1;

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

    const std::vector<std::string> args = split_on_spaces(*line);
    if (!args.empty()) state.last_status = run_command(args, state);
  }
  return state.last_status;
}
