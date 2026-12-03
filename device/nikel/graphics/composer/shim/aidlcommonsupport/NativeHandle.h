#pragma once

#include <aidl/android/hardware/common/NativeHandle.h>
#include <cutils/native_handle.h>

namespace android {

bool isAidlNativeHandleEmpty(const aidl::android::hardware::common::NativeHandle& handle);

// Does not dup the fds; the returned handle must be freed with
// native_handle_delete() and its fds stay owned by the AIDL object.
native_handle_t* makeFromAidl(const aidl::android::hardware::common::NativeHandle& handle);

// Dups the fds; the caller owns them and must use native_handle_close() +
// native_handle_delete().
native_handle_t* dupFromAidl(const aidl::android::hardware::common::NativeHandle& handle);

}  // namespace android
