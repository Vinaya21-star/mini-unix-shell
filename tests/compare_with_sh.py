"""Runs 20 commands in minish and in sh and compares what they did.

Each command runs in a fresh folder with the same input files. Output, exit
status and every file left in the folder must match. Error messages are worded
differently, so only whether there was one is compared.

Usage: python3 compare_with_sh.py <path to minish>
"""

import os
import subprocess
import sys
import tempfile

WORDS = "fox\nbox\nant\nfox\nmix\nbee\nbox\nfox\n"

COMMANDS = [
    "cat file | grep x | sort | uniq -c > out.txt",
    "echo hello world",
    "echo 'single  |  quoted' \"double  >  quoted\"",
    "printf '[%s]' a '' \"\" b",
    "echo a\"b c\"'d e'f",
    "wc -l < file",
    "sort < file > sorted",
    "echo one > log\necho two >> log\ncat log",
    "echo new > file",
    "sort -r file | head -n 2",
    "cat file|tr a-z A-Z|sort|uniq|wc -l",
    "yes | head -n 1",
    "head -c 300000 /dev/zero | cat | wc -c",
    "cd sub\npwd\ncd ..\npwd",
    "cd sub | cat\npwd | cat",
    "false | true",
    "grep nothing file",
    "no-such-command",
    "cat < no-such-file",
    "sh -c 'kill -TERM $$'",
]


def outcome(shell, command):
    with tempfile.TemporaryDirectory() as root:
        # Always the same folder name, so that pwd prints the same thing.
        folder = os.path.join(os.path.realpath(root), "work")
        os.makedirs(os.path.join(folder, "sub"))
        with open(os.path.join(folder, "file"), "w") as file:
            file.write(WORDS)

        result = subprocess.run([shell], input=command + "\n", cwd=folder,
                                text=True, capture_output=True, timeout=20)
        files = {}
        for name in sorted(os.listdir(folder)):
            path = os.path.join(folder, name)
            if os.path.isfile(path):
                with open(path) as file:
                    files[name] = file.read()
        return {
            "stdout": result.stdout.replace(root, "ROOT"),
            "status": result.returncode,
            "printed an error": result.stderr != "",
            "files": files,
        }


def main():
    minish = os.path.abspath(sys.argv[1])
    different = 0
    for command in COMMANDS:
        ours, expected = outcome(minish, command), outcome("sh", command)
        same = ours == expected
        print("same     " if same else "DIFFERENT", command.replace("\n", "; "))
        if not same:
            different += 1
            print("  minish:", ours)
            print("  sh:    ", expected)
    print(f"{len(COMMANDS) - different} of {len(COMMANDS)} commands match sh")
    return 1 if different else 0


if __name__ == "__main__":
    sys.exit(main())
