# Mini Unix shell

`minish` is a small Unix shell in C++20 that runs lines such as `cat file | grep x | sort | uniq -c > out.txt`. It starts programs and connects them with `fork`, `execvp`, `pipe`, `dup2` and `waitpid`, without `system()` or `popen()`.

It supports programs with arguments, `cd`, `pwd`, `exit`, `<`, `>`, `>>`, pipelines of any length, single and double quotes, and Ctrl-C.

## Build, run, test

Needs Linux, CMake 3.20+, a C++20 compiler, Python 3 and `ps`. The first build downloads GoogleTest.

```bash
cmake -B build -DASAN=ON && cmake --build build
./build/minish
ctest --test-dir build --output-on-failure
```

`-DASAN=ON` adds the address and undefined-behaviour checks; leave it out for normal use.

## Design

| Part | Job |
|---|---|
| `line_reader` | Reads a line one byte at a time, because commands share the same input and must find everything after their own line. |
| `tokenizer` | Splits a line into typed tokens, so a quoted `"\|"` is a word and a bare `\|` is a pipe. |
| `parser` | Turns tokens into a `Pipeline` or throws `SyntaxError`. It never starts a process. |
| `executor` | Opens files, creates pipes, forks, waits. |
| `builtins` | `cd`, `pwd` and `exit`. |

- **Pipelines:** the shell creates all pipes, forks once per command, closes its own pipe ends and waits for every child. Each child also closes every end. One forgotten write end would leave a reader waiting forever, so a small `UniqueFd` class does the closing.
- **Built-ins:** on its own line a built-in runs in the shell, also with a redirection. It writes to a descriptor passed as a parameter, so the shell's own output is never replaced. Inside a pipeline it runs in a child, as in `sh`: `cd / | cat` and `exit | cat` don't affect the shell.
- **Signals:** the shell ignores `SIGINT`. Children set `SIGINT` and `SIGPIPE` back to the default, since `execvp` keeps ignored signals ignored.
- **Failures:** if `pipe` or `fork` fails partway, the shell closes every pipe, terminates the commands already started and reaps them.
- **Exit status:** that of the last command; 127 not found, 126 can't be run, 128 + n killed by signal n, 2 syntax error, 1 failed redirection. A plain `exit` or the end of the input returns the last status.

## Results

64 tests pass with ASan and UBSan, and in Release builds with g++ 16.2.1 and with clang++. Measured on an Intel Core i7-14700HX, Linux 7.3.8, g++ 16.2.1 with `-DASAN=ON`, with a desktop session running:

- `tests/compare_with_sh.py`: 20 of 20 commands match `sh` (bash) in output, exit status and files written.
- `tests/leak_test.py`: after 1,000 command lines, 3 open descriptors before and 3 after, no zombies.
- `tests/terminal_test.py`: Ctrl-C typed in a pseudo-terminal stops a command or a whole pipeline, and the shell goes on.

Not tested: macOS, WSL2, and `dash` as `sh`.

## Known limits

- No variables, wildcards, `;`, `&`, `&&`, `2>`, backslash escapes or job control. Those characters are ordinary text, so `ls 2>err` passes `2` to `ls` as an argument. `||` is a syntax error.
- Two redirections of the same kind (`> a > b`) are a syntax error; `sh` opens both. Input is always opened before output, whatever their order.
- `pwd` shows the real folder, with symbolic links resolved, and `cd -` isn't supported.
- Ctrl-C at the prompt drops the typed text but doesn't show a new prompt. A Ctrl-C in the instant between `fork` and the child's signal reset is lost; press it again.
- Ctrl-Z and Ctrl-\ also act on the shell itself.
- `> pipe` on a named pipe without a reader blocks the shell, and Ctrl-C can't stop it.
