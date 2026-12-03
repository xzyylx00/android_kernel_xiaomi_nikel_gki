// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <android/log.h>

#define NIKEL_VIBRATOR_LOG_TAG "nikel-vibrator"
#define ALOGI(...) __android_log_print(ANDROID_LOG_INFO, NIKEL_VIBRATOR_LOG_TAG, __VA_ARGS__)
#define ALOGW(...) __android_log_print(ANDROID_LOG_WARN, NIKEL_VIBRATOR_LOG_TAG, __VA_ARGS__)
#define ALOGE(...) __android_log_print(ANDROID_LOG_ERROR, NIKEL_VIBRATOR_LOG_TAG, __VA_ARGS__)
#define ALOGD(...) __android_log_print(ANDROID_LOG_DEBUG, NIKEL_VIBRATOR_LOG_TAG, __VA_ARGS__)
