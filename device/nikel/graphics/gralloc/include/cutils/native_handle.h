/*
 * Minimal libcutils-compatible native_handle_t for the nikel gralloc build.
 *
 * This is an ABI-exact copy of the struct layout from
 *   AOSP/system/core/libcutils/include/cutils/native_handle.h
 * (Apache-2.0).  The functions are implemented locally in
 * src/native_handle.cpp so that the mapper can be linked with the NDK only
 * (the NDK does not ship libcutils headers or stubs).
 */

#ifndef NIKEL_GRALLOC_CUTILS_NATIVE_HANDLE_H_
#define NIKEL_GRALLOC_CUTILS_NATIVE_HANDLE_H_

#include <stdalign.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define NATIVE_HANDLE_MAX_FDS 1024
#define NATIVE_HANDLE_MAX_INTS 1024

#define NATIVE_HANDLE_DECLARE_STORAGE(name, maxFds, maxInts) \
    alignas(native_handle_t) char(name)[sizeof(native_handle_t) + sizeof(int) * ((maxFds) + (maxInts))]

typedef struct native_handle {
    int version; /* sizeof(native_handle_t) */
    int numFds;  /* number of file-descriptors at &data[0] */
    int numInts; /* number of ints at &data[numFds] */
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wzero-length-array"
#endif
    int data[0]; /* numFds + numInts ints */
#if defined(__clang__)
#pragma clang diagnostic pop
#endif
} native_handle_t;

typedef const native_handle_t* buffer_handle_t;

native_handle_t* native_handle_init(char* storage, int numFds, int numInts);
native_handle_t* native_handle_create(int numFds, int numInts);
native_handle_t* native_handle_clone(const native_handle_t* handle);
int native_handle_close(const native_handle_t* h);
int native_handle_delete(native_handle_t* h);

#ifdef __cplusplus
}
#endif

#endif /* NIKEL_GRALLOC_CUTILS_NATIVE_HANDLE_H_ */
