#pragma once

#include <errno.h>
#include <stdlib.h>

#include <string>

namespace android::base {

template <typename T>
bool ParseInt(const std::string& s, T* out, int base = 10) {
    if (s.empty()) return false;
    errno = 0;
    char* end = nullptr;
    long long value = strtoll(s.c_str(), &end, base);
    if (errno != 0 || end == s.c_str() || *end != '\0') return false;
    *out = static_cast<T>(value);
    return true;
}

template <typename T>
bool ParseUint(const std::string& s, T* out, int base = 10) {
    if (s.empty()) return false;
    errno = 0;
    char* end = nullptr;
    unsigned long long value = strtoull(s.c_str(), &end, base);
    if (errno != 0 || end == s.c_str() || *end != '\0') return false;
    *out = static_cast<T>(value);
    return true;
}

}  // namespace android::base
