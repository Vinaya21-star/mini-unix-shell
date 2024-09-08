#pragma once

#include <unistd.h>

#include <utility>

#include "util.hpp"

// Owns one file descriptor and closes it, like unique_ptr does for memory. This
// way no error path can forget a close, which for a pipe would mean a hang.
class UniqueFd {
 public:
  UniqueFd() = default;
  explicit UniqueFd(int fd) : fd_(fd) {}
  ~UniqueFd() { reset(); }

  UniqueFd(UniqueFd&& other) noexcept : fd_(std::exchange(other.fd_, -1)) {}
  UniqueFd& operator=(UniqueFd&& other) noexcept {
    if (this != &other) {
      reset();
      fd_ = std::exchange(other.fd_, -1);
    }
    return *this;
  }
  UniqueFd(const UniqueFd&) = delete;
  UniqueFd& operator=(const UniqueFd&) = delete;

  int get() const { return fd_; }
  bool is_open() const { return fd_ >= 0; }

  void reset() {
    if (fd_ >= 0 && close(fd_) < 0) report_error("close");
    fd_ = -1;
  }

 private:
  int fd_ = -1;
};
