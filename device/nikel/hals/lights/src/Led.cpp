/*
 * nikel lights HAL - sysfs LED helper.
 */
#include "Led.h"

#include <android/log.h>
#include <fcntl.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#define LOG_TAG "nikel-lights"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

namespace nikel {
namespace lights {
namespace {

bool ReadIntFile(const std::string& path, int* value) {
    int fd = open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    char buffer[32];
    ssize_t count = read(fd, buffer, sizeof(buffer) - 1);
    int savedErrno = errno;
    close(fd);
    if (count <= 0) {
        errno = savedErrno;
        return false;
    }
    buffer[count] = '\0';
    char* end = nullptr;
    long parsed = strtol(buffer, &end, 10);
    if (end == buffer) {
        return false;
    }
    *value = static_cast<int>(parsed);
    return true;
}

}  // namespace

Led::Led(std::string directory, std::string name)
    : directory_(std::move(directory)),
      name_(std::move(name)),
      brightnessPath_(directory_ + "/brightness"),
      maxPath_(directory_ + "/max_brightness") {}

bool Led::Exists() const {
    return access(brightnessPath_.c_str(), F_OK) == 0;
}

int Led::MaxBrightness() {
    if (maxBrightness_ > 0) {
        return maxBrightness_;
    }
    int value = 0;
    if (ReadIntFile(maxPath_, &value) && value > 0) {
        maxBrightness_ = value;
    } else {
        LOGI("%s: cannot read %s, assuming 255", name_.c_str(), maxPath_.c_str());
        maxBrightness_ = 255;
    }
    return maxBrightness_;
}

bool Led::SetBrightness(int level) {
    int max = MaxBrightness();
    if (level < 0) {
        level = 0;
    }
    if (level > max) {
        level = max;
    }

    int fd = open(brightnessPath_.c_str(), O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        LOGE("%s: open %s failed: %s", name_.c_str(), brightnessPath_.c_str(),
             strerror(errno));
        return false;
    }

    char buffer[16];
    int length = snprintf(buffer, sizeof(buffer), "%d\n", level);
    ssize_t written = write(fd, buffer, static_cast<size_t>(length));
    int savedErrno = errno;
    close(fd);

    if (written != length) {
        LOGE("%s: write %s (%d) failed: %s", name_.c_str(), brightnessPath_.c_str(),
             level, written < 0 ? strerror(savedErrno) : "short write");
        return false;
    }
    return true;
}

}  // namespace lights
}  // namespace nikel
