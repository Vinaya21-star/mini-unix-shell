#pragma once

#include <stdexcept>
#include <string>
#include <vector>

enum class TokenType { Word, Pipe, Input, Output, Append };  // text | < > >>

// The type is what keeps a quoted "|" (a Word) apart from a bare | (a Pipe).
struct Token {
  TokenType type;
  std::string text;

  bool operator==(const Token&) const = default;
};

class SyntaxError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

// Splits a line into words and operators. Throws SyntaxError if a quote is
// never closed.
std::vector<Token> tokenize(const std::string& line);
