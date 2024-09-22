"""Runs 1,000 command lines in one shell, then looks for zombies and open files.

The lines run one after the other, so only a handful of processes exist at once.

Usage: python3 leak_test.py <path to minish>
"""

import os
import signal
import subprocess
import sys
import tempfile

LINES = [
    "true",
    "echo text | cat > f",
    "sort < f | uniq -c | cat > /dev/null",
    "no-such-command",
    "true | no-such-command | cat",
    "cat < no-such-file | cat",
    "pwd > f",
    "cd / | cat",
    "ls |",
    "yes | head -n 1 > /dev/null",
]
BATCHES = 100
TIME_LIMIT = 100  # seconds


def open_files(pid):
    """Like ls -l /proc/<pid>/fd: each descriptor and what it refers to."""
    folder = f"/proc/{pid}/fd"
    return {fd: os.readlink(f"{folder}/{fd}") for fd in os.listdir(folder)}


def children(pid):
    """The shell's children in ps. A zombie has state Z and <defunct>."""
    result = subprocess.run(["ps", "--ppid", str(pid), "-o", "pid=,stat=,args="],
                            text=True, capture_output=True)
    return result.stdout.splitlines()


def out_of_time(signal_number, frame):
    raise TimeoutError(f"not finished after {TIME_LIMIT} seconds")


def main():
    minish = os.path.abspath(sys.argv[1])
    signal.signal(signal.SIGALRM, out_of_time)
    signal.alarm(TIME_LIMIT)

    with tempfile.TemporaryDirectory() as folder:
        shell = subprocess.Popen([minish], cwd=folder, text=True,
                                 stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                 stderr=subprocess.DEVNULL)
        try:
            def run(lines):
                # Once the marker comes back, every line before it has finished.
                shell.stdin.write("\n".join(lines) + "\necho batch done\n")
                shell.stdin.flush()
                if shell.stdout.readline() != "batch done\n":
                    raise RuntimeError("the shell stopped or printed other text")

            run([])
            files_before = open_files(shell.pid)
            for _ in range(BATCHES):
                run(LINES)
            # The marker is printed by a child that may not have been reaped yet.
            # The built-in pwd runs in the shell, after that child is gone.
            shell.stdin.write("pwd\n")
            shell.stdin.flush()
            shell.stdout.readline()

            files_after = open_files(shell.pid)
            left_over = children(shell.pid)
            shell.stdin.close()
            status = shell.wait()
        finally:
            shell.kill()  # does nothing if the shell has already ended
            shell.wait()

    print(f"command lines run: {len(LINES) * BATCHES}")
    print(f"open files before: {len(files_before)}, after: {len(files_after)}")
    print(f"children left, zombies included: {len(left_over)}")
    for line in left_over:
        print("  " + line)
    ok = files_after == files_before and not left_over and status == 0
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
