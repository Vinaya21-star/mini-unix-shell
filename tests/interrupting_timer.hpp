#pragma once

#include <gtest/gtest.h>
#include <signal.h>
#include <sys/time.h>

// While alive, delivers SIGALRM every 10 ms to a handler installed without
// SA_RESTART, so blocking system calls keep failing with EINTR.
class InterruptingTimer {
 public:
  InterruptingTimer() {
    ticks = 0;
    struct sigaction action {};
    action.sa_handler = [](int) { ticks = ticks + 1; };
    EXPECT_EQ(sigaction(SIGALRM, &action, &old_action_), 0);
    const itimerval every_10ms{{0, 10'000}, {0, 10'000}};
    EXPECT_EQ(setitimer(ITIMER_REAL, &every_10ms, nullptr), 0);
  }

  ~InterruptingTimer() {
    const itimerval off{};
    setitimer(ITIMER_REAL, &off, nullptr);
    sigaction(SIGALRM, &old_action_, nullptr);
  }

  InterruptingTimer(const InterruptingTimer&) = delete;
  InterruptingTimer& operator=(const InterruptingTimer&) = delete;

  static inline volatile sig_atomic_t ticks = 0;

 private:
  struct sigaction old_action_ {};
};
