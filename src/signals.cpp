#include "signals.hpp"

#include <signal.h>

#include "util.hpp"

bool set_signal(int signal_number, void (*handler)(int)) {
  struct sigaction action {};
  action.sa_handler = handler;
  if (sigaction(signal_number, &action, nullptr) < 0) {
    report_error("sigaction");
    return false;
  }
  return true;
}
