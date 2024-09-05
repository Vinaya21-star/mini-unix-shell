#pragma once

#include <string>
#include <vector>

// Runs one program, waits for it and returns its exit status: 127 if it was not
// found, 126 if it could not be run, 128 + n if signal n killed it.
int run_command(const std::vector<std::string>& args);
