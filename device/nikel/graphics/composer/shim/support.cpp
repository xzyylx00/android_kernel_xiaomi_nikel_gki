/*
 * Small support library for the NDK-only composer build: it implements the
 * handful of libbase/libcutils/libsync/libaidlcommonsupport entry points that
 * the forked composer code uses.
 */
#include <aidlcommonsupport/NativeHandle.h>
#include <android-base/properties.h>
#include <cutils/native_handle.h>
#include <fcntl.h>
#include <poll.h>
#include <string.h>
#include <sys/system_properties.h>
#include <unistd.h>

#include <cerrno>
#include <cstdlib>
#include <string>

namespace android::base {

std::string GetProperty(const std::string& key, const std::string& default_value) {
    char value[PROP_VALUE_MAX] = {};
    int len = __system_property_get(key.c_str(), value);
    if (len <= 0) return default_value;
    return std::string(value, static_cast<size_t>(len));
}

}  // namespace android::base

extern "C" {

native_handle_t* native_handle_init(char* storage, int numFds, int numInts) {
    if ((reinterpret_cast<uintptr_t>(storage) % alignof(native_handle_t)) != 0) {
        errno = EINVAL;
        return nullptr;
    }
    auto* handle = reinterpret_cast<native_handle_t*>(storage);
    handle->version = sizeof(native_handle_t);
    handle->numFds = numFds;
    handle->numInts = numInts;
    return handle;
}

native_handle_t* native_handle_create(int numFds, int numInts) {
    if (numFds < 0 || numInts < 0 || numFds > NATIVE_HANDLE_MAX_FDS ||
        numInts > NATIVE_HANDLE_MAX_INTS) {
        errno = EINVAL;
        return nullptr;
    }
    const size_t bytes = sizeof(native_handle_t) + sizeof(int) * (numFds + numInts);
    auto* handle = static_cast<native_handle_t*>(malloc(bytes));
    if (handle != nullptr) {
        handle->version = sizeof(native_handle_t);
        handle->numFds = numFds;
        handle->numInts = numInts;
    }
    return handle;
}

int native_handle_close(const native_handle_t* h) {
    if (h == nullptr) return 0;
    if (h->version != sizeof(native_handle_t)) return -EINVAL;
    for (int i = 0; i < h->numFds; ++i) {
        if (h->data[i] >= 0) close(h->data[i]);
    }
    return 0;
}

int native_handle_delete(native_handle_t* h) {
    if (h == nullptr) return 0;
    free(h);
    return 0;
}

native_handle_t* native_handle_clone(const native_handle_t* handle) {
    native_handle_t* clone = native_handle_create(handle->numFds, handle->numInts);
    if (clone == nullptr) return nullptr;
    for (int i = 0; i < handle->numFds; ++i) {
        clone->data[i] = dup(handle->data[i]);
        if (clone->data[i] == -1) {
            clone->numFds = i;
            native_handle_close(clone);
            native_handle_delete(clone);
            return nullptr;
        }
    }
    memcpy(clone->data + handle->numFds, handle->data + handle->numFds,
           sizeof(int) * handle->numInts);
    return clone;
}

}  // extern "C"

namespace android {

using aidl::android::hardware::common::NativeHandle;

bool isAidlNativeHandleEmpty(const NativeHandle& handle) {
    return handle.fds.empty() && handle.ints.empty();
}

static native_handle_t* fromAidl(const NativeHandle& handle, bool doDup) {
    native_handle_t* to = native_handle_create(handle.fds.size(), handle.ints.size());
    if (to == nullptr) return nullptr;
    for (size_t i = 0; i < handle.fds.size(); i++) {
        int fd = handle.fds[i].get();
        to->data[i] = doDup ? fcntl(fd, F_DUPFD_CLOEXEC, 0) : fd;
    }
    if (!handle.ints.empty()) {
        memcpy(to->data + handle.fds.size(), handle.ints.data(), handle.ints.size() * sizeof(int));
    }
    return to;
}

native_handle_t* makeFromAidl(const NativeHandle& handle) {
    return fromAidl(handle, false /* doDup */);
}

native_handle_t* dupFromAidl(const NativeHandle& handle) {
    return fromAidl(handle, true /* doDup */);
}

}  // namespace android

int sync_wait(int fd, int timeout) {
    if (fd < 0) {
        errno = EINVAL;
        return -1;
    }
    struct pollfd pfd = {
        .fd = fd,
        .events = POLLIN,
        .revents = 0,
    };
    return poll(&pfd, 1, timeout);
}
