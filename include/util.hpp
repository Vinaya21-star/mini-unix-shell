#pragma once

#include <string>
#include <string_view>

// Prints "minish: <what>: <reason for errno>" to standard error.
void report_error(const std::string& what);

// Prints "minish: <message>" to standard error, for errors without an errno.
void print_error(const std::string& message);

// Writes all of `text`, continuing after short writes and signals.
// Returns false with errno set if the write fails.
bool write_all(int fd, std::string_view text);
