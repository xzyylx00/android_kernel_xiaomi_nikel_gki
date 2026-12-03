// Minimal libbase-compatible shims for the NDK-only composer build.
#pragma once

#include <fcntl.h>
#include <unistd.h>

namespace android::base {

class unique_fd {
  public:
    unique_fd() = default;
    explicit unique_fd(int fd) : fd_(fd) {}
    ~unique_fd() { reset(); }

    unique_fd(unique_fd&& other) noexcept : fd_(other.release()) {}
    unique_fd& operator=(unique_fd&& other) noexcept {
        if (this != &other) reset(other.release());
        return *this;
    }

    unique_fd(const unique_fd&) = delete;
    unique_fd& operator=(const unique_fd&) = delete;

    int get() const { return fd_; }
    bool ok() const { return fd_ != -1; }
    explicit operator bool() const { return ok(); }
    operator int() const { return fd_; }

    int release() {
        int fd = fd_;
        fd_ = -1;
        return fd;
    }

    void reset(int fd = -1) {
        if (fd_ != -1 && fd_ != fd) close(fd_);
        fd_ = fd;
    }

    int dup() const {
        if (!ok()) return -1;
        return fcntl(fd_, F_DUPFD_CLOEXEC, 0);
    }

  private:
    int fd_ = -1;
};

}  // namespace android::base
