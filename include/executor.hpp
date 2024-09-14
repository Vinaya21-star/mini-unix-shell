#pragma once

#include "builtins.hpp"
#include "parser.hpp"

// Runs all commands of the pipeline at the same time, waits for every one and
// returns the exit status of the last: 127 if the program was not found, 126 if
// it could not be run, 128 + n if signal n killed it.
int run(const Pipeline& pipeline, ShellState& state);
