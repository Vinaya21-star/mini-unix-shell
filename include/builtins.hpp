#pragma once

#include <string>
#include <vector>

struct ShellState {
  int last_status = 0;  // what a plain `exit`, or the end of the input, returns
  bool exit_requested = false;
};

bool is_builtin(const std::string& name);

// Runs the built-in named by args[0] inside the calling process and returns its
// exit status. Normal output goes to `out_fd`, errors to standard error.
int run_builtin(const std::vector<std::string>& args, int out_fd,
                ShellState& state);
