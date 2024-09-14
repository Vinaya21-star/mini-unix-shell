"""Runs minish in a real terminal (a pseudo-terminal) and presses Ctrl-C and Ctrl-D.

The test only writes the byte a keyboard would send. Turning it into SIGINT is
the kernel's job, so this covers the same path as a real key press.

Usage: python3 terminal_test.py <path to minish>
"""

import os
import pty
import select
import signal
import sys
import time
import unittest

MINISH = ""
CTRL_C = "\x03"
CTRL_D = "\x04"
PROMPT = "minish$ "
TIMEOUT = 10  # seconds


class Terminal:
    """minish on the other side of a pseudo-terminal."""

    def __init__(self):
        self.unread = ""
        self.pid, self.fd = pty.fork()
        if self.pid == 0:
            os.execv(MINISH, [MINISH])

    def type(self, text):
        os.write(self.fd, text.encode())

    def read_until(self, wanted):
        """Returns the output up to and including `wanted`."""
        deadline = time.monotonic() + TIMEOUT
        while wanted not in self.unread:
            left = deadline - time.monotonic()
            if left <= 0 or not select.select([self.fd], [], [], left)[0]:
                raise AssertionError(f"no {wanted!r} in {self.unread!r}")
            self.unread += os.read(self.fd, 4096).decode()
        end = self.unread.index(wanted) + len(wanted)
        result, self.unread = self.unread[:end], self.unread[end:]
        return result

    def children(self):
        """Names of the shell's child processes."""
        with open(f"/proc/{self.pid}/task/{self.pid}/children") as file:
            pids = file.read().split()
        names = []
        for pid in pids:
            try:
                with open(f"/proc/{pid}/comm") as file:
                    names.append(file.read().strip())
            except FileNotFoundError:
                pass  # it ended in the meantime
        return names

    def wait_for_children(self, names):
        deadline = time.monotonic() + TIMEOUT
        while self.children() != names:
            if time.monotonic() > deadline:
                raise AssertionError(f"children are {self.children()}")
            time.sleep(0.01)

    def wait_for_exit(self):
        """Returns the shell's exit status, or minus the signal that killed it."""
        deadline = time.monotonic() + TIMEOUT
        while time.monotonic() < deadline:
            pid, status = os.waitpid(self.pid, os.WNOHANG)
            if pid == self.pid:
                self.pid = None
                return os.waitstatus_to_exitcode(status)
            time.sleep(0.01)
        raise AssertionError("the shell did not exit")

    def close(self):
        os.close(self.fd)
        if self.pid is not None:
            os.kill(self.pid, signal.SIGKILL)
            os.waitpid(self.pid, 0)


class TerminalTest(unittest.TestCase):
    def setUp(self):
        self.terminal = Terminal()
        self.addCleanup(self.terminal.close)
        self.terminal.read_until(PROMPT)

    def assert_shell_works(self):
        # The quotes make the output differ from the echo of the typed line.
        self.terminal.type("echo al''ive\n")
        self.terminal.read_until("alive\r\n" + PROMPT)

    def test_ctrl_c_stops_the_command_but_not_the_shell(self):
        self.terminal.type("sleep 30\n")
        self.terminal.wait_for_children(["sleep"])
        started = time.monotonic()
        self.terminal.type(CTRL_C)
        self.terminal.read_until("^C\r\n" + PROMPT)
        self.assertLess(time.monotonic() - started, 5)
        self.assertEqual(self.terminal.children(), [])
        self.assert_shell_works()

    def test_ctrl_c_stops_every_command_of_a_pipeline(self):
        self.terminal.type("sleep 30 | sleep 30 | cat\n")
        self.terminal.wait_for_children(["sleep", "sleep", "cat"])
        self.terminal.type(CTRL_C)
        self.terminal.read_until("^C\r\n" + PROMPT)
        self.assertEqual(self.terminal.children(), [])
        self.assert_shell_works()

    def test_ctrl_c_gives_status_130(self):
        self.terminal.type("sleep 30\n")
        self.terminal.wait_for_children(["sleep"])
        self.terminal.type(CTRL_C)
        self.terminal.read_until("^C\r\n" + PROMPT)
        self.terminal.type("exit\n")
        self.assertEqual(self.terminal.wait_for_exit(), 130)

    def test_ctrl_c_at_the_prompt_drops_the_typed_text(self):
        self.terminal.type("exit 9")
        self.terminal.read_until("exit 9")
        self.terminal.type(CTRL_C)
        self.terminal.read_until("^C")
        self.assert_shell_works()

    def test_ctrl_d_on_an_empty_line_exits(self):
        self.terminal.type(CTRL_D)
        self.assertEqual(self.terminal.wait_for_exit(), 0)


if __name__ == "__main__":
    MINISH = sys.argv.pop(1)
    unittest.main()
