// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <android/log.h>

#define NIKEL_CAMERA_TORCH_LOG_TAG "nikel-camera-torch"
#define ALOGI(...) \
    __android_log_print(ANDROID_LOG_INFO, NIKEL_CAMERA_TORCH_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) \
    __android_log_print(ANDROID_LOG_WARN, NIKEL_CAMERA_TORCH_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) \
    __android_log_print(ANDROID_LOG_ERROR, NIKEL_CAMERA_TORCH_LOG_TAG, __VA_ARGS__)
#define ALOGD(...) \
    __android_log_print(ANDROID_LOG_DEBUG, NIKEL_CAMERA_TORCH_LOG_TAG, __VA_ARGS__)
