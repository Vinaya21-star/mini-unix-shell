#include "executor.hpp"

#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>

#include "util.hpp"

namespace {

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

int run_command(const std::vector<std::string>& args) {
  const pid_t pid = fork();
  if (pid < 0) {
    report_error("fork");
    return 1;
  }
  if (pid == 0) exec_program(args);
  return wait_for(pid);
}
