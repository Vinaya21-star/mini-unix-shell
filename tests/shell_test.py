"""End-to-end tests: feed lines to the real minish program and check the result.

Usage: python3 shell_test.py <path to minish>
"""

import os
import subprocess
import sys
import tempfile
import unittest

MINISH = ""


class ShellTest(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.folder = folder.name

    def run_shell(self, script, **options):
        return subprocess.run(
            [MINISH], input=script, cwd=self.folder, text=True,
            capture_output=True, timeout=20, **options)


class RunningCommands(ShellTest):
    def test_no_input_exits_cleanly(self):
        result = self.run_shell("")
        self.assertEqual((result.stdout, result.stderr, result.returncode),
                         ("", "", 0))

    def test_runs_each_line(self):
        result = self.run_shell("echo one\necho  two   words\n")
        self.assertEqual(result.stdout, "one\ntwo words\n")

    def test_blank_lines_are_ignored(self):
        result = self.run_shell("\n   \n\t\necho ok\n")
        self.assertEqual((result.stdout, result.stderr), ("ok\n", ""))

    def test_unknown_command_leaves_one_shell(self):
        # A child that failed to _exit would also run the echo.
        result = self.run_shell("no-such-command\necho once\n")
        self.assertEqual(result.stdout, "once\n")
        self.assertIn("minish: no-such-command:", result.stderr)

    def test_command_can_read_the_shell_input(self):
        result = self.run_shell("cat\nthis goes to cat\n")
        self.assertEqual(result.stdout, "this goes to cat\n")

    def test_quotes_group_words_and_keep_empty_ones(self):
        result = self.run_shell("printf '[%s]' \"a  b\" '' '|'\n")
        self.assertEqual(result.stdout, "[a  b][][|]")


class SyntaxErrors(ShellTest):
    def test_message_status_and_the_shell_goes_on(self):
        for line in ["| ls", "ls |", "ls >", "echo 'abc", 'echo "abc']:
            with self.subTest(line=line):
                result = self.run_shell(line + "\n")
                self.assertEqual((result.stdout, result.returncode), ("", 2))
                self.assertIn("minish: syntax error:", result.stderr)

                result = self.run_shell(line + "\necho alive\n")
                self.assertEqual(result.stdout, "alive\n")


class BuiltIns(ShellTest):
    def test_cd_changes_the_shell_and_its_children(self):
        result = self.run_shell("cd /usr\npwd\n/usr/bin/pwd\nprintenv PWD\n")
        self.assertEqual(result.stdout, "/usr\n/usr\n/usr\n")

    def test_cd_without_argument_goes_home(self):
        result = self.run_shell("cd\npwd\n", env={**os.environ, "HOME": "/usr"})
        self.assertEqual(result.stdout, "/usr\n")

    def test_exit_stops_reading(self):
        result = self.run_shell("exit 7\necho never\n")
        self.assertEqual((result.stdout, result.returncode), ("", 7))

    def test_plain_exit_returns_last_status(self):
        self.assertEqual(self.run_shell("false\nexit\n").returncode, 1)

    def test_end_of_input_returns_last_status(self):
        self.assertEqual(self.run_shell("no-such-command\n").returncode, 127)
        self.assertEqual(self.run_shell("false\ntrue\n").returncode, 0)


if __name__ == "__main__":
    MINISH = sys.argv.pop(1)
    unittest.main()
