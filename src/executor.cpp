#include "executor.hpp"

#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <string>
#include <vector>

#include "unique_fd.hpp"
#include "util.hpp"

namespace {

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

// The whole life of a child after fork. noexcept because an exception escaping
// from here would unwind into the shell's main loop and leave a second shell.
[[noreturn]] void run_child(const Command& command) noexcept {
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
  if (WIFSIGNALED(status)) return 128 + WTERMSIG(status);
  return WEXITSTATUS(status);
}

}  // namespace

int run(const Pipeline& pipeline, ShellState& state) {
  if (pipeline.commands.empty()) return state.last_status;
  if (pipeline.commands.size() > 1) {
    print_error("pipes are not supported yet");
    return 1;
  }

  // These run in the shell itself: a child that calls chdir changes only its own
  // folder, and a child that exits leaves the shell running.
  const Command& command = pipeline.commands[0];
  if (needs_no_program(command)) return run_without_program(command, state);

  const pid_t pid = fork();
  if (pid < 0) {
    report_error("fork");
    return 1;
  }
  if (pid == 0) run_child(command);
  return wait_for(pid);
}
