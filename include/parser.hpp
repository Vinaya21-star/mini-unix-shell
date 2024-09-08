#pragma once

#include <optional>
#include <string>
#include <vector>

#include "tokenizer.hpp"

struct Command {
  std::vector<std::string> args;  // empty for a bare redirection like `> file`
  std::optional<std::string> input_file;
  std::optional<std::string> output_file;
  bool append = false;
};

struct Pipeline {
  std::vector<Command> commands;  // joined by |; empty for a blank line
};

// Only builds the data structure; it never opens a file or starts a process.
// Throws SyntaxError if the tokens don't form a pipeline.
Pipeline parse(const std::vector<Token>& tokens);
