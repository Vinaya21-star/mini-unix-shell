#include "tokenizer.hpp"

std::vector<Token> tokenize(const std::string& line) {
  // execvp takes C strings, so a NUL would silently cut an argument short.
  if (line.find('\0') != std::string::npos) {
    throw SyntaxError("unexpected NUL byte");
  }

  std::vector<Token> tokens;
  std::string word;
  // Separate from word.empty(), because "" is a real, empty argument.
  bool in_word = false;

  const auto finish_word = [&] {
    if (in_word) tokens.push_back({TokenType::Word, word});
    word.clear();
    in_word = false;
  };

  for (std::size_t i = 0; i < line.size(); ++i) {
    const char c = line[i];
    switch (c) {
      case ' ':
      case '\t':
        finish_word();
        break;
      case '|':
        finish_word();
        tokens.push_back({TokenType::Pipe, "|"});
        break;
      case '<':
        finish_word();
        tokens.push_back({TokenType::Input, "<"});
        break;
      case '>':
        finish_word();
        if (i + 1 < line.size() && line[i + 1] == '>') {
          tokens.push_back({TokenType::Append, ">>"});
          ++i;
        } else {
          tokens.push_back({TokenType::Output, ">"});
        }
        break;
      case '\'':
      case '"': {
        // Everything up to the matching quote is plain text. The word goes on
        // afterwards, so a"b c"d is the single word: ab cd.
        const std::size_t end = line.find(c, i + 1);
        if (end == std::string::npos) {
          throw SyntaxError(std::string("missing closing ") + c);
        }
        word.append(line, i + 1, end - i - 1);
        in_word = true;
        i = end;
        break;
      }
      default:
        word.push_back(c);
        in_word = true;
    }
  }
  finish_word();
  return tokens;
}
