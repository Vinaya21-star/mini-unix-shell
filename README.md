# Mini Unix Shell

A small Linux shell for learning how one process starts another. It runs one command per line and includes `cd`, `pwd`, and `exit`.

## Run it

Use a C++20 compiler and CMake 3.20 or newer. The first build fetches GoogleTest.

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

The integration test needs Python 3. Run this in the shell you already use.

```bash
./build/minish
```

At the prompt, try `pwd`, `cd /tmp`, `pwd`, `ls`, and `exit`.

## How it works

Start in [main.cpp](src/main.cpp), where a line becomes a list of words. [executor.cpp](src/executor.cpp) forks, starts an external command with `execvp`, and waits for it. `cd` runs inside the shell because a child changing directories would leave the parent in its original directory.

## Try changing it

Run a command that does not exist and then run `pwd`. Trace what the child returns and why the prompt still works.

## Scope

Arguments are split on whitespace. The exercise covers one command at a time, without quoting, pipelines, or redirection.
