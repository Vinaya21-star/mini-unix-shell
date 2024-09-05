#include "builtins.hpp"

#include <unistd.h>

#include <charconv>
#include <cstdlib>
#include <filesystem>
#include <system_error>

#include "util.hpp"

namespace {

int run_cd(const std::vector<std::string>& args) {
  if (args.size() > 2) {
    print_error("cd: too many arguments");
    return 1;
  }

  std::string folder;
  if (args.size() == 2) {
    folder = args[1];
  } else {
    const char* home = std::getenv("HOME");
    if (home == nullptr) {
      print_error("cd: HOME is not set");
      return 1;
    }
    folder = home;
  }

  if (chdir(folder.c_str()) < 0) {
    report_error("cd: " + folder);
    return 1;
  }

  // Programs may trust PWD instead of asking the kernel, so keep it correct.
  std::error_code error;
  const std::string now = std::filesystem::current_path(error).string();
  if (error || setenv("PWD", now.c_str(), 1) < 0) report_error("cd: PWD");
  return 0;
}

int run_pwd(int out_fd) {
  std::error_code error;
  const std::string folder = std::filesystem::current_path(error).string();
  if (error) {
    print_error("pwd: " + error.message());
    return 1;
  }
  if (!write_all(out_fd, folder + "\n")) {
    report_error("pwd: write");
    return 1;
  }
  return 0;
}

int run_exit(const std::vector<std::string>& args, ShellState& state) {
  if (args.size() > 2) {
    print_error("exit: too many arguments");
    return 1;  // like sh, stay open: the line was probably a mistake
  }

  state.exit_requested = true;
  if (args.size() == 1) return state.last_status;

  const std::string& text = args[1];
  int status = 0;
  const auto [end, error] =
      std::from_chars(text.data(), text.data() + text.size(), status);
  if (error != std::errc() || end != text.data() + text.size()) {
    print_error("exit: " + text + ": not a number");
    return 2;
  }
  return status & 0xFF;  // the kernel keeps only the low 8 bits
}

}  // namespace

bool is_builtin(const std::string& name) {
  return name == "cd" || name == "pwd" || name == "exit";
}

int run_builtin(const std::vector<std::string>& args, int out_fd,
                ShellState& state) {
  if (args[0] == "cd") return run_cd(args);
  if (args[0] == "pwd") return run_pwd(out_fd);
  return run_exit(args, state);
}
