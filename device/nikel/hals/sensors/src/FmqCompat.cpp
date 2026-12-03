/*
 * Copyright (C) 2026 The nikel-gki project
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * FMQ support shims.
 *
 * The vendor libfmq.so shipped by the GSI is built with the platform libc++
 * (std::__1), while this HAL is built with the NDK libc++ (std::__ndk1).
 * EventFlag's public functions take std::atomic<uint32_t>*, so the mangled
 * names differ and the prebuilt library cannot be used directly.  We compile
 * EventFlag.cpp into this binary instead (see build-sensors.sh), and provide
 * the small non-template details:: helpers here.
 */

#include <log/log.h>

#include <cstdlib>
#include <cstring>
#include <string>

namespace android {
namespace hardware {
namespace details {

void logError(const std::string& message) {
    ALOGE("%s", message.c_str());
}

void errorWriteLog(int tag, const char* message) {
    ALOGE("FMQ errorWriteLog tag=0x%x: %s", tag, message != nullptr ? message : "");
}

void check(bool exp) {
    if (!exp) {
        ALOGE("FMQ internal check failed");
        std::abort();
    }
}

void check(bool exp, const char* message) {
    if (!exp) {
        ALOGE("FMQ internal check failed: %s", message != nullptr ? message : "");
        std::abort();
    }
}

}  // namespace details
}  // namespace hardware
}  // namespace android
