#include "parser.hpp"

namespace {

bool is_empty(const Command& command) {
  return command.args.empty() && !command.input_file && !command.output_file;
}

}  // namespace

Pipeline parse(const std::vector<Token>& tokens) {
  if (tokens.empty()) return {};

  Pipeline pipeline;
  Command current;

  const auto finish_command = [&] {
    if (is_empty(current)) {
      throw SyntaxError("missing command next to |");
    }
    pipeline.commands.push_back(current);
    current = Command{};
  };

  for (std::size_t i = 0; i < tokens.size(); ++i) {
    const Token& token = tokens[i];
    if (token.type == TokenType::Word) {
      current.args.push_back(token.text);
      continue;
    }
    if (token.type == TokenType::Pipe) {
      finish_command();
      continue;
    }

    // What is left is a redirection, and the next token must be its file name.
    if (i + 1 == tokens.size() || tokens[i + 1].type != TokenType::Word) {
      throw SyntaxError("missing file name after " + token.text);
    }
    const std::string& file = tokens[++i].text;

    std::optional<std::string>& target = token.type == TokenType::Input
                                             ? current.input_file
                                             : current.output_file;
    // sh opens every file and uses the last one. Refusing is simpler, and safer
    // than dropping one of them without a word.
    if (target) {
      throw SyntaxError("more than one " + token.text + " file for a command");
    }
    target = file;
    if (token.type == TokenType::Append) current.append = true;
  }
  finish_command();
  return pipeline;
}
