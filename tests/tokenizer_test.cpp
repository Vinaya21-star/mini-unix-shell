#include "tokenizer.hpp"

#include <gtest/gtest.h>

namespace {

using enum TokenType;
using Tokens = std::vector<Token>;

TEST(Tokenizer, BlankLinesHaveNoTokens) {
  EXPECT_EQ(tokenize(""), Tokens{});
  EXPECT_EQ(tokenize(" \t  "), Tokens{});
}

TEST(Tokenizer, SplitsOnSpacesAndTabs) {
  EXPECT_EQ(tokenize("  ls \t -l  "), (Tokens{{Word, "ls"}, {Word, "-l"}}));
}

TEST(Tokenizer, OperatorsNeedNoSpaces) {
  EXPECT_EQ(tokenize("a<b|c>d>>e"),
            (Tokens{{Word, "a"}, {Input, "<"}, {Word, "b"}, {Pipe, "|"},
                    {Word, "c"}, {Output, ">"}, {Word, "d"}, {Append, ">>"},
                    {Word, "e"}}));
}

TEST(Tokenizer, ThreeArrowsAreAppendThenOutput) {
  EXPECT_EQ(tokenize(">>>"), (Tokens{{Append, ">>"}, {Output, ">"}}));
}

TEST(Tokenizer, QuotesKeepSpaces) {
  EXPECT_EQ(tokenize("'a  b' \"c  d\""),
            (Tokens{{Word, "a  b"}, {Word, "c  d"}}));
}

TEST(Tokenizer, QuotedOperatorsAreText) {
  EXPECT_EQ(tokenize("echo \"|\" '>' \"a>>b\" |"),
            (Tokens{{Word, "echo"}, {Word, "|"}, {Word, ">"}, {Word, "a>>b"},
                    {Pipe, "|"}}));
}

TEST(Tokenizer, EmptyQuotesAreEmptyWords) {
  EXPECT_EQ(tokenize("a '' \"\""), (Tokens{{Word, "a"}, {Word, ""}, {Word, ""}}));
}

TEST(Tokenizer, QuotesJoinTheSurroundingWord) {
  EXPECT_EQ(tokenize("a\"b c\"'d e'f"), (Tokens{{Word, "ab cd ef"}}));
  EXPECT_EQ(tokenize("a''b"), (Tokens{{Word, "ab"}}));
}

TEST(Tokenizer, OneQuoteInsideTheOther) {
  EXPECT_EQ(tokenize("\"it's\" 'say \"hi\"'"),
            (Tokens{{Word, "it's"}, {Word, "say \"hi\""}}));
}

TEST(Tokenizer, UnclosedQuoteIsAnError) {
  EXPECT_THROW(tokenize("echo 'abc"), SyntaxError);
  EXPECT_THROW(tokenize("echo \"abc'"), SyntaxError);
  EXPECT_THROW(tokenize("'"), SyntaxError);
}

TEST(Tokenizer, NulByteIsAnError) {
  EXPECT_THROW(tokenize(std::string("a\0b", 3)), SyntaxError);
  EXPECT_THROW(tokenize(std::string("'a\0b'", 5)), SyntaxError);
}

TEST(Tokenizer, OtherBytesAreOrdinaryText) {
  EXPECT_EQ(tokenize("\xC3\xA5\x01\xFF"), (Tokens{{Word, "\xC3\xA5\x01\xFF"}}));
}

}  // namespace
