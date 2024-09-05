#pragma once

#include <optional>
#include <string>

// Reads one line from `fd`, without its newline. Returns nullopt at the end of
// the input. A last line that has no newline is still returned.
std::optional<std::string> read_line(int fd);
