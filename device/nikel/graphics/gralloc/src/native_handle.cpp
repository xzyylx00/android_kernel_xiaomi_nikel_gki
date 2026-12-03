/*
 * Local libcutils native_handle_t implementation (ABI-compatible).
 * Mirrors AOSP/system/core/libcutils/native_handle.cpp (Apache-2.0).
 */

#include <cutils/native_handle.h>

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

native_handle_t* native_handle_init(char* storage, int numFds, int numInts) {
    if (!storage || numFds < 0 || numInts < 0 || numFds > NATIVE_HANDLE_MAX_FDS ||
        numInts > NATIVE_HANDLE_MAX_INTS) {
        errno = EINVAL;
        return nullptr;
    }
    native_handle_t* h = reinterpret_cast<native_handle_t*>(storage);
    h->version = sizeof(native_handle_t);
    h->numFds = numFds;
    h->numInts = numInts;
    memset(h->data, 0, sizeof(int) * (numFds + numInts));
    return h;
}

native_handle_t* native_handle_create(int numFds, int numInts) {
    if (numFds < 0 || numInts < 0 || numFds > NATIVE_HANDLE_MAX_FDS ||
        numInts > NATIVE_HANDLE_MAX_INTS ||
        (size_t)(numFds + numInts) > (SIZE_MAX - sizeof(native_handle_t)) / sizeof(int)) {
        errno = EINVAL;
        return nullptr;
    }
    size_t size = sizeof(native_handle_t) + sizeof(int) * (numFds + numInts);
    native_handle_t* h = static_cast<native_handle_t*>(malloc(size));
    if (!h) return nullptr;
    return native_handle_init(reinterpret_cast<char*>(h), numFds, numInts);
}

native_handle_t* native_handle_clone(const native_handle_t* handle) {
    if (!handle || handle->numFds < 0 || handle->numInts < 0) {
        errno = EINVAL;
        return nullptr;
    }
    native_handle_t* h = native_handle_create(handle->numFds, handle->numInts);
    if (!h) return nullptr;
    for (int i = 0; i < handle->numFds; i++) {
        int fd = dup(handle->data[i]);
        if (fd < 0) {
            int saved = errno;
            native_handle_close(h);
            native_handle_delete(h);
            errno = saved;
            return nullptr;
        }
        h->data[i] = fd;
    }
    memcpy(h->data + h->numFds, handle->data + handle->numFds, sizeof(int) * handle->numInts);
    return h;
}

int native_handle_close(const native_handle_t* h) {
    if (!h) return 0;
    int saved = 0;
    for (int i = 0; i < h->numFds; i++) {
        if (h->data[i] >= 0 && close(h->data[i]) < 0 && !saved) saved = errno;
    }
    return saved ? -saved : 0;
}

int native_handle_delete(native_handle_t* h) {
    if (!h) return 0;
    free(h);
    return 0;
}
