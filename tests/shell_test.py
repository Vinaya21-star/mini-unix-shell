"""End-to-end tests: feed lines to the real minish program and check the result.

Usage: python3 shell_test.py <path to minish>
"""

import os
import signal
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

    def test_death_by_signal_is_reported(self):
        result = self.run_shell("sh -c 'kill -SEGV $$'\n")
        self.assertEqual(result.returncode, 128 + signal.SIGSEGV)
        self.assertIn("minish: Segmentation fault", result.stderr)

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


class Redirection(ShellTest):
    def path(self, name):
        return os.path.join(self.folder, name)

    def read(self, name):
        with open(self.path(name)) as file:
            return file.read()

    def test_output_replaces_and_append_adds(self):
        self.run_shell("echo old > f\necho new > f\necho more >> f\n")
        self.assertEqual(self.read("f"), "new\nmore\n")

    def test_append_creates_the_file(self):
        self.run_shell("echo first >> f\n")
        self.assertEqual(self.read("f"), "first\n")

    def test_input(self):
        result = self.run_shell("echo text > f\ncat < f\n")
        self.assertEqual(result.stdout, "text\n")

    def test_input_and_output_together(self):
        self.run_shell("printf 'b\\na\\n' > f\nsort < f > g\n")
        self.assertEqual(self.read("g"), "a\nb\n")

    def test_missing_input_stops_the_command(self):
        result = self.run_shell("echo no < missing\n")
        self.assertEqual((result.stdout, result.returncode), ("", 1))
        self.assertIn("minish: missing: No such file", result.stderr)

    def test_failed_output_stops_the_command(self):
        result = self.run_shell("touch ran > /no/such/folder/f\n")
        self.assertEqual(result.returncode, 1)
        self.assertFalse(os.path.exists(self.path("ran")))

    def test_bare_redirection_empties_the_file(self):
        result = self.run_shell("echo x > f\n> f\n")
        self.assertEqual((self.read("f"), result.returncode), ("", 0))

    def test_built_in_output_does_not_redirect_the_shell(self):
        result = self.run_shell("cd /usr\npwd > " + self.path("f") + "\npwd\n")
        self.assertEqual((self.read("f"), result.stdout), ("/usr\n", "/usr\n"))

    def test_built_in_does_not_run_if_redirection_fails(self):
        result = self.run_shell("cd /usr < missing\nexit 5 < missing\npwd\n")
        self.assertEqual(result.stdout, os.path.realpath(self.folder) + "\n")

    def test_built_in_with_redirection_still_changes_the_shell(self):
        result = self.run_shell("cd /usr > f\npwd\nexit 5 > /dev/null\n")
        self.assertEqual((result.stdout, result.returncode), ("/usr\n", 5))

    def test_programs_inherit_no_extra_descriptors(self):
        # ls itself opens the folder it lists, as descriptor 3.
        result = self.run_shell("ls /proc/self/fd < /dev/null > f\ncat f\n")
        self.assertEqual(result.stdout.split(), ["0", "1", "2", "3"])


class Pipes(ShellTest):
    def test_two_and_four_commands(self):
        result = self.run_shell("printf 'b\\na\\n' | sort\n"
                                "printf 'x\\ny\\nx\\n' | grep x | sort | uniq -c\n")
        self.assertEqual(result.stdout.split(), ["a", "b", "2", "x"])

    def test_fifty_commands(self):
        result = self.run_shell("echo through" + " | cat" * 49 + "\n")
        self.assertEqual(result.stdout, "through\n")

    def test_ends_when_the_reader_stops_early(self):
        result = self.run_shell("yes | head -n 1\necho next\n")
        self.assertEqual(result.stdout, "y\nnext\n")

    def test_sigpipe_works_even_if_the_parent_ignored_it(self):
        # Python ignores SIGPIPE, and restore_signals=False passes that on.
        result = self.run_shell("yes | head -n 1\n", restore_signals=False)
        self.assertEqual((result.stdout, result.stderr), ("y\n", ""))

    def test_files_take_the_place_of_pipes(self):
        result = self.run_shell("echo file > f\n"
                                "echo a | cat < f\n"
                                "echo b > g | wc -c\n"
                                "cat g\n")
        self.assertEqual(result.stdout.split(), ["file", "0", "b"])

    def test_programs_inherit_no_pipe_ends(self):
        result = self.run_shell("true | ls /proc/self/fd | cat | cat\n")
        self.assertEqual(result.stdout.split(), ["0", "1", "2", "3"])

    def test_built_ins_run_in_a_child(self):
        result = self.run_shell("cd /usr\n"
                                "pwd | cat\n"
                                "cd / | cat\n"
                                "true | cd /\n"
                                "pwd\n"
                                "exit 3 | cat\n"
                                "true | exit 4\n")
        self.assertEqual((result.stdout, result.returncode), ("/usr\n/usr\n", 4))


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


class OddParents(ShellTest):
    """Settings that a new program inherits from the one that started it."""

    def test_ignored_sigchld(self):
        def ignore_sigchld():
            signal.signal(signal.SIGCHLD, signal.SIG_IGN)

        result = self.run_shell("sh -c 'exit 6'\n", preexec_fn=ignore_sigchld)
        self.assertEqual((result.stderr, result.returncode), ("", 6))

    def test_closed_standard_output(self):
        # The pipe must not get number 1: echo would close its own output.
        result = self.run_shell("echo text | cat > f\npwd | cat\n",
                                preexec_fn=lambda: os.close(1))
        self.assertEqual((result.stderr, result.returncode), ("", 0))
        with open(os.path.join(self.folder, "f")) as file:
            self.assertEqual(file.read(), "text\n")

    def test_closed_standard_input(self):
        result = self.run_shell("", preexec_fn=lambda: os.close(0))
        self.assertEqual((result.stderr, result.returncode), ("", 0))


if __name__ == "__main__":
    MINISH = sys.argv.pop(1)
    unittest.main()
