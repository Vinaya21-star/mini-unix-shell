#include "executor.hpp"

#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <string>
#include <vector>

#include "signals.hpp"
#include "unique_fd.hpp"
#include "util.hpp"

namespace {

struct Pipe {
  UniqueFd read_end;
  UniqueFd write_end;
};

bool create_pipes(std::size_t count, std::vector<Pipe>& pipes) {
  for (std::size_t i = 0; i < count; ++i) {
    int fds[2];
    if (pipe(fds) < 0) {
      report_error("pipe");
      return false;
    }
    pipes.push_back({UniqueFd(fds[0]), UniqueFd(fds[1])});
  }
  return true;
}

// The files named by a command's < > >>. Not open where none was given.
struct RedirectedFiles {
  UniqueFd input;
  UniqueFd output;
};

// Reports the error and returns a closed UniqueFd if the file can't be opened.
UniqueFd open_file(const std::string& path, int flags) {
  int fd;
  do {
    fd = open(path.c_str(), flags, 0666);  // the umask removes bits from 0666
  } while (fd < 0 && errno == EINTR);
  if (fd < 0) report_error(path);
  return UniqueFd(fd);
}

bool open_redirections(const Command& command, RedirectedFiles& files) {
  if (command.input_file) {
    files.input = open_file(*command.input_file, O_RDONLY);
    if (!files.input.is_open()) return false;
  }
  if (command.output_file) {
    const int mode = command.append ? O_APPEND : O_TRUNC;
    files.output = open_file(*command.output_file, O_WRONLY | O_CREAT | mode);
    if (!files.output.is_open()) return false;
  }
  return true;
}

// Commands the shell handles without starting a program: the built-ins, and a
// bare redirection such as `> file`, which only creates or empties the file.
bool needs_no_program(const Command& command) {
  return command.args.empty() || is_builtin(command.args[0]);
}

// Runs such a command in this process. Built-ins never read input and take the
// output as a parameter, so the shell's own standard input and output are never
// replaced and don't have to be restored.
int run_without_program(const Command& command, ShellState& state) {
  RedirectedFiles files;
  if (!open_redirections(command, files)) return 1;
  if (command.args.empty()) return 0;
  const int out_fd = files.output.is_open() ? files.output.get() : STDOUT_FILENO;
  return run_builtin(command.args, out_fd, state);
}

// Makes `target` (standard input or output) refer to the same file as `fd`.
void replace_fd_or_exit(int fd, int target) {
  if (dup2(fd, target) < 0) {
    report_error("dup2");
    _exit(1);
  }
}

void set_signal_or_exit(int signal_number, void (*handler)(int)) {
  if (!set_signal(signal_number, handler)) _exit(1);
}

// Replaces this process with the program. If that fails the child must end here:
// returning would leave two shells reading the same input. _exit rather than
// exit, so the parent's atexit handlers don't run a second time in the child.
[[noreturn]] void exec_program(const std::vector<std::string>& args) {
  std::vector<char*> argv;
  for (const std::string& arg : args) {
    // execvp takes char* for historical reasons but doesn't modify the text.
    argv.push_back(const_cast<char*>(arg.c_str()));
  }
  argv.push_back(nullptr);

  execvp(argv[0], argv.data());
  const int exec_errno = errno;
  report_error(args[0]);
  _exit(exec_errno == ENOENT ? 127 : 126);
}

// The whole life of the child for command number `index`, after fork. pipes[i]
// goes from command i to command i + 1. noexcept because an exception escaping
// from here would unwind into the shell's main loop and leave a second shell.
[[noreturn]] void run_child(const Pipeline& pipeline, std::size_t index,
                            std::vector<Pipe>& pipes,
                            ShellState& state) noexcept {
  // The shell ignores Ctrl-C, and execvp keeps ignored signals ignored. Without
  // this, Ctrl-C would not stop the program either.
  set_signal_or_exit(SIGINT, SIG_DFL);

  // `yes | head -n 1` ends because writing to a pipe without a reader kills
  // `yes`. execvp keeps ignored signals ignored, so if minish was started with
  // SIGPIPE ignored (Python does that), programs would get a write error instead.
  set_signal_or_exit(SIGPIPE, SIG_DFL);

  if (index > 0) {
    replace_fd_or_exit(pipes[index - 1].read_end.get(), STDIN_FILENO);
  }
  if (index < pipes.size()) {
    replace_fd_or_exit(pipes[index].write_end.get(), STDOUT_FILENO);
  }
  // Close every pipe end, including those of other commands. A write end left
  // open anywhere means the reader never sees the end of the data.
  pipes.clear();

  // In a pipeline the built-ins run in a child, as in sh, so `cd / | cat` and
  // `exit | cat` have no effect on the shell.
  const Command& command = pipeline.commands[index];
  if (needs_no_program(command)) _exit(run_without_program(command, state));

  // After the pipes, so that a file named by the command takes their place.
  RedirectedFiles files;
  if (!open_redirections(command, files)) _exit(1);
  if (files.input.is_open()) {
    replace_fd_or_exit(files.input.get(), STDIN_FILENO);
  }
  if (files.output.is_open()) {
    replace_fd_or_exit(files.output.get(), STDOUT_FILENO);
  }
  // The program should see only descriptors 0, 1 and 2, not the originals.
  files.input.reset();
  files.output.reset();

  exec_program(command.args);
}

int wait_for(pid_t pid) {
  int status = 0;
  while (waitpid(pid, &status, 0) < 0) {
    if (errno == EINTR) continue;
    report_error("waitpid");
    return 1;
  }
  if (WIFSIGNALED(status)) {
    const int signal_number = WTERMSIG(status);
    // Say so, or a crash would look like a program with nothing to print. Ctrl-C
    // and a reader that stopped early are normal ways to end.
    if (signal_number != SIGINT && signal_number != SIGPIPE) {
      print_error(strsignal(signal_number));
    }
    return 128 + signal_number;
  }
  return WEXITSTATUS(status);
}

}  // namespace

int run(const Pipeline& pipeline, ShellState& state) {
  if (pipeline.commands.empty()) return state.last_status;

  // On their own, these run in the shell itself: a child that calls chdir changes
  // only its own folder, and a child that exits leaves the shell running.
  const std::size_t count = pipeline.commands.size();
  if (count == 1 && needs_no_program(pipeline.commands[0])) {
    return run_without_program(pipeline.commands[0], state);
  }

  std::vector<Pipe> pipes;
  if (!create_pipes(count - 1, pipes)) return 1;

  std::vector<pid_t> children;
  bool all_started = true;
  for (std::size_t i = 0; i < count; ++i) {
    const pid_t pid = fork();
    if (pid < 0) {
      report_error("fork");
      all_started = false;
      break;
    }
    if (pid == 0) run_child(pipeline, i, pipes, state);
    children.push_back(pid);
  }

  // Close the shell's copies before waiting, or the readers would never finish.
  pipes.clear();

  // A pipeline with a missing part can't give a right answer, and something like
  // `sleep 1000` would keep the wait below from returning.
  if (!all_started) {
    for (const pid_t pid : children) {
      if (kill(pid, SIGTERM) < 0) report_error("kill");
    }
  }

  int status = 0;
  for (const pid_t pid : children) status = wait_for(pid);
  return all_started ? status : 1;  // the status of the last command
}
