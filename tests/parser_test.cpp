#include "parser.hpp"

#include <gtest/gtest.h>

#include <random>

namespace {

using Args = std::vector<std::string>;

Pipeline parse_line(const std::string& line) { return parse(tokenize(line)); }

TEST(Parser, BlankLineHasNoCommands) {
  EXPECT_TRUE(parse_line("   ").commands.empty());
}

TEST(Parser, OneCommand) {
  const Pipeline pipeline = parse_line("ls -l '' src");
  ASSERT_EQ(pipeline.commands.size(), 1u);
  const Command& command = pipeline.commands[0];
  EXPECT_EQ(command.args, (Args{"ls", "-l", "", "src"}));
  EXPECT_EQ(command.input_file, std::nullopt);
  EXPECT_EQ(command.output_file, std::nullopt);
}

TEST(Parser, ManyCommands) {
  const Pipeline pipeline = parse_line("cat f | grep x | sort | uniq -c > out");
  ASSERT_EQ(pipeline.commands.size(), 4u);
  EXPECT_EQ(pipeline.commands[1].args, (Args{"grep", "x"}));
  EXPECT_EQ(pipeline.commands[2].output_file, std::nullopt);
  EXPECT_EQ(pipeline.commands[3].args, (Args{"uniq", "-c"}));
  EXPECT_EQ(pipeline.commands[3].output_file, "out");
}

TEST(Parser, RedirectionsMayAppearAnywhere) {
  const Command command = parse_line("<in sort >>out -r").commands.at(0);
  EXPECT_EQ(command.args, (Args{"sort", "-r"}));
  EXPECT_EQ(command.input_file, "in");
  EXPECT_EQ(command.output_file, "out");
  EXPECT_TRUE(command.append);
}

TEST(Parser, SingleArrowDoesNotAppend) {
  EXPECT_FALSE(parse_line("ls > out").commands.at(0).append);
}

TEST(Parser, RedirectionWithoutCommandIsAllowed) {
  const Command command = parse_line("> out").commands.at(0);
  EXPECT_TRUE(command.args.empty());
  EXPECT_EQ(command.output_file, "out");
}

TEST(Parser, QuotedOperatorsAreArguments) {
  const Pipeline pipeline = parse_line("echo '|' \">\" out");
  ASSERT_EQ(pipeline.commands.size(), 1u);
  EXPECT_EQ(pipeline.commands[0].args, (Args{"echo", "|", ">", "out"}));
}

TEST(Parser, QuotedOperatorCanBeAFileName) {
  EXPECT_EQ(parse_line("ls > '|'").commands.at(0).output_file, "|");
}

class ParserRejects : public testing::TestWithParam<const char*> {};

TEST_P(ParserRejects, WithSyntaxError) {
  EXPECT_THROW(parse_line(GetParam()), SyntaxError);
}

INSTANTIATE_TEST_SUITE_P(BadLines, ParserRejects,
                         testing::Values("| ls", "ls |", "|", "ls || wc",
                                         "ls | | wc", "ls >", "ls >>", "ls <",
                                         "ls > | wc", "ls > > out", "ls << in",
                                         "ls > a > b", "ls > a >> b",
                                         "cat < a < b"));

TEST(Parser, RandomLinesParseOrGiveSyntaxError) {
  std::mt19937 random(5);  // fixed seed, so a failure can be repeated
  const std::string alphabet = "ab |<>'\"\t\\\xFF";
  int parsed = 0;
  int rejected = 0;
  for (int i = 0; i < 20'000; ++i) {
    std::string line(random() % 12, ' ');
    for (char& c : line) c = alphabet[random() % alphabet.size()];
    try {
      for (const Command& command : parse_line(line).commands) {
        EXPECT_TRUE(!command.args.empty() || command.input_file ||
                    command.output_file)
            << line;
      }
      ++parsed;
    } catch (const SyntaxError&) {
      ++rejected;
    }
  }
  EXPECT_GT(parsed, 1000);
  EXPECT_GT(rejected, 1000);
}

}  // namespace
