"""End-to-end tests: feed lines to the real minish program and check the result.

Usage: python3 shell_test.py <path to minish>
"""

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


if __name__ == "__main__":
    MINISH = sys.argv.pop(1)
    unittest.main()
