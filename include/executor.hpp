#pragma once

#include "builtins.hpp"
#include "parser.hpp"

// Runs one built-in or program, waits for it and returns its exit status: 127 if
// the program was not found, 126 if it could not be run, 128 + n if signal n
// killed it.
int run(const Pipeline& pipeline, ShellState& state);
