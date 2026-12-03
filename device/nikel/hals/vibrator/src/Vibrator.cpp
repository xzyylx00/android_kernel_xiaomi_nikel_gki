// SPDX-License-Identifier: Apache-2.0
/*
 * Real vibrator backend for nikel (MT6797 / MT6351 PMIC).
 *
 * The kernel driver nikel_vibrator.ko exposes the Android timed-output
 * interface.  A write of N milliseconds turns LDO_VIBR_CON on and schedules
 * the off work after N ms; a write of 0 cancels it.  The PMIC output voltage
 * is fixed by the DT (VOSEL=5, 2.8 V), so amplitude and frequency are not
 * controllable from userspace.  The HAL therefore advertises only on/off,
 * callback, and simple composition support.
 */

#include "Vibrator.h"

#include "Log.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <thread>
#include <unistd.h>

namespace aidl::android::hardware::vibrator {

Vibrator::Vibrator() {
    mCapabilities = IVibrator::CAP_ON_CALLBACK | IVibrator::CAP_PERFORM_CALLBACK |
                    IVibrator::CAP_COMPOSE_EFFECTS;
}

bool Vibrator::writeEnableLocked(int32_t durationMs) {
    if (durationMs < 0) {
        durationMs = 0;
    }
    if (durationMs > kMaxSingleWriteMs) {
        durationMs = kMaxSingleWriteMs;
    }

    int fd = open(kEnablePath, O_WRONLY | O_CLOEXEC);
    if (fd < 0) {
        ALOGE("open(%s) failed: %s", kEnablePath, strerror(errno));
        return false;
    }

    char buf[24];
    int len = snprintf(buf, sizeof(buf), "%d\n", durationMs);
    ssize_t written;
    do {
        written = write(fd, buf, static_cast<size_t>(len));
    } while (written < 0 && errno == EINTR);
    int savedErrno = errno;
    close(fd);

    if (written != len) {
        ALOGE("write(%s, %d ms) failed: %s", kEnablePath, durationMs,
              written < 0 ? strerror(savedErrno) : "short write");
        return false;
    }
    ALOGD("wrote %d ms to %s", durationMs, kEnablePath);
    return true;
}

void Vibrator::notifyComplete(const std::shared_ptr<IVibratorCallback>& callback) {
    if (callback == nullptr) {
        return;
    }
    std::thread([callback] {
        auto status = callback->onComplete();
        if (!status.isOk()) {
            ALOGW("IVibratorCallback::onComplete failed");
        }
    }).detach();
}

bool Vibrator::dispatchVibrate(int32_t timeoutMs,
                               const std::shared_ptr<IVibratorCallback>& callback) {
    if (timeoutMs <= 0) {
        std::shared_ptr<IVibratorCallback> previous;
        {
            std::lock_guard lock(mMutex);
            previous = mCallback;
            mCallback = nullptr;
            stopLocked();
        }
        notifyComplete(previous);
        notifyComplete(callback);
        return true;
    }

    const int32_t firstChunk = std::min(timeoutMs, kMaxSingleWriteMs);
    std::shared_ptr<IVibratorCallback> previous;
    uint64_t generation;

    {
        std::lock_guard lock(mMutex);
        if (!writeEnableLocked(firstChunk)) {
            return false;
        }
        generation = ++mGeneration;
        previous = mCallback;
        mCallback = callback;
    }

    // The framework normally calls off()/on() serially, but never leave a
    // previous caller waiting forever if a new request supersedes it.
    if (previous != nullptr && previous != callback) {
        notifyComplete(previous);
    }

    if (timeoutMs <= firstChunk && callback == nullptr) {
        return true;
    }

    auto self = this->ref<Vibrator>();
    std::thread([self, callback, generation, timeoutMs, firstChunk] {
        int32_t remaining = timeoutMs - firstChunk;
        usleep(static_cast<useconds_t>(firstChunk) * 1000);

        // nikel_vibrator clamps a single sysfs write to 10 s.  For longer
        // requests, keep re-arming the timer until the requested total has
        // elapsed.  A newer request (or off()) bumps mGeneration and stops us.
        while (remaining > 0) {
            const int32_t chunk = std::min(remaining, kMaxSingleWriteMs);
            {
                std::lock_guard lock(self->mMutex);
                if (self->mGeneration != generation) {
                    return;
                }
                if (!self->writeEnableLocked(chunk)) {
                    ALOGE("failed to re-arm vibrator for %d ms", chunk);
                    break;
                }
            }
            usleep(static_cast<useconds_t>(chunk) * 1000);
            remaining -= chunk;
        }

        std::shared_ptr<IVibratorCallback> done;
        {
            std::lock_guard lock(self->mMutex);
            if (self->mGeneration != generation) {
                return;
            }
            done = self->mCallback;
            self->mCallback = nullptr;
            self->mGeneration++;
        }
        if (done != nullptr) {
            auto status = done->onComplete();
            if (!status.isOk()) {
                ALOGW("IVibratorCallback::onComplete failed");
            }
        }
    }).detach();

    return true;
}

void Vibrator::stopLocked() {
    ++mGeneration;
    (void)writeEnableLocked(0);
}

ndk::ScopedAStatus Vibrator::getCapabilities(int32_t* _aidl_return) {
    std::lock_guard lock(mMutex);
    *_aidl_return = mCapabilities;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::off() {
    std::shared_ptr<IVibratorCallback> callback;
    {
        std::lock_guard lock(mMutex);
        callback = mCallback;
        mCallback = nullptr;
        stopLocked();
    }
    ALOGI("off");
    notifyComplete(callback);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::on(int32_t timeoutMs,
                                const std::shared_ptr<IVibratorCallback>& callback) {
    if (timeoutMs < 0) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    if (timeoutMs == 0) {
        return off();
    }
    if (!dispatchVibrate(timeoutMs, callback)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_SERVICE_SPECIFIC);
    }
    ALOGI("on(%d ms)", timeoutMs);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::perform(Effect effect, EffectStrength strength,
                                     const std::shared_ptr<IVibratorCallback>& callback,
                                     int32_t* _aidl_return) {
    if (effect != Effect::CLICK && effect != Effect::TICK) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }
    if (strength != EffectStrength::LIGHT && strength != EffectStrength::MEDIUM &&
        strength != EffectStrength::STRONG) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    if (!dispatchVibrate(kPrimitiveDurationMs, callback)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_SERVICE_SPECIFIC);
    }
    ALOGI("perform(effect=%d, strength=%d) -> %d ms", static_cast<int>(effect),
          static_cast<int>(strength), kPrimitiveDurationMs);
    *_aidl_return = kPrimitiveDurationMs;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getSupportedEffects(std::vector<Effect>* _aidl_return) {
    *_aidl_return = {Effect::CLICK, Effect::TICK};
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::setAmplitude(float amplitude) {
    if (amplitude <= 0.0f || amplitude > 1.0f) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    // The PMIC output is fixed at 2.8 V.  Accept the scale so callers that
    // ignore the capability mask do not fail, but do not advertise
    // CAP_AMPLITUDE_CONTROL.
    {
        std::lock_guard lock(mMutex);
        mAmplitude = amplitude;
    }
    ALOGI("setAmplitude(%f) accepted but hardware is fixed-voltage", amplitude);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::setExternalControl(bool enabled) {
    if (enabled) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }
    return off();
}

ndk::ScopedAStatus Vibrator::getCompositionDelayMax(int32_t* _aidl_return) {
    *_aidl_return = kCompositionDelayMaxMs;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getCompositionSizeMax(int32_t* _aidl_return) {
    *_aidl_return = kCompositionSizeMax;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getSupportedPrimitives(
        std::vector<CompositePrimitive>* _aidl_return) {
    *_aidl_return = {
            CompositePrimitive::NOOP,       CompositePrimitive::CLICK,
            CompositePrimitive::THUD,       CompositePrimitive::SPIN,
            CompositePrimitive::QUICK_RISE, CompositePrimitive::SLOW_RISE,
            CompositePrimitive::QUICK_FALL, CompositePrimitive::LIGHT_TICK,
            CompositePrimitive::LOW_TICK,
    };
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getPrimitiveDuration(CompositePrimitive primitive,
                                                  int32_t* _aidl_return) {
    switch (primitive) {
        case CompositePrimitive::NOOP:
            *_aidl_return = 0;
            return ndk::ScopedAStatus::ok();
        case CompositePrimitive::CLICK:
        case CompositePrimitive::THUD:
        case CompositePrimitive::SPIN:
        case CompositePrimitive::QUICK_RISE:
        case CompositePrimitive::SLOW_RISE:
        case CompositePrimitive::QUICK_FALL:
        case CompositePrimitive::LIGHT_TICK:
        case CompositePrimitive::LOW_TICK:
            *_aidl_return = kPrimitiveDurationMs;
            return ndk::ScopedAStatus::ok();
    }
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Vibrator::compose(const std::vector<CompositeEffect>& composite,
                                     const std::shared_ptr<IVibratorCallback>& callback) {
    if (composite.empty() || composite.size() > kCompositionSizeMax) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }

    int64_t totalDurationMs = 0;
    for (const auto& effect : composite) {
        if (effect.delayMs < 0 || effect.delayMs > kCompositionDelayMaxMs) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        }
        if (effect.scale < 0.0f || effect.scale > 1.0f) {
            return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
        }
        int32_t durationMs = 0;
        auto status = getPrimitiveDuration(effect.primitive, &durationMs);
        if (!status.isOk()) {
            return status;
        }
        totalDurationMs += effect.delayMs + durationMs;
    }

    if (totalDurationMs <= 0) {
        notifyComplete(callback);
        return ndk::ScopedAStatus::ok();
    }
    // Avoid pathological overflow, then let the worker split >10 s requests.
    const int32_t total = static_cast<int32_t>(std::min<int64_t>(totalDurationMs, 600000));
    if (!dispatchVibrate(total, callback)) {
        return ndk::ScopedAStatus::fromExceptionCode(EX_SERVICE_SPECIFIC);
    }
    ALOGI("compose(%zu entries) -> %d ms", composite.size(), total);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getSupportedAlwaysOnEffects(std::vector<Effect>* _aidl_return) {
    _aidl_return->clear();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::alwaysOnEnable(int32_t id, Effect effect,
                                            EffectStrength strength) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Vibrator::alwaysOnDisable(int32_t id) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

// These legacy/optional queries are not advertised through getCapabilities()
// (the PMIC has no frequency or amplitude control).  Return the AOSP example
// values anyway so VibratorInfo loading never fails on a missing method.
ndk::ScopedAStatus Vibrator::getResonantFrequency(float* _aidl_return) {
    *_aidl_return = 150.0f;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getQFactor(float* _aidl_return) {
    *_aidl_return = 11.0f;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getFrequencyResolution(float* _aidl_return) {
    *_aidl_return = 1.0f;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getFrequencyMinimum(float* _aidl_return) {
    *_aidl_return = 140.0f;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getBandwidthAmplitudeMap(std::vector<float>* _aidl_return) {
    *_aidl_return = std::vector<float>(21, 1.0f);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getPwlePrimitiveDurationMax(int32_t* _aidl_return) {
    *_aidl_return = 16383;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getPwleCompositionSizeMax(int32_t* _aidl_return) {
    *_aidl_return = 127;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getSupportedBraking(std::vector<Braking>* _aidl_return) {
    *_aidl_return = {Braking::NONE, Braking::CLAB};
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::composePwle(
        const std::vector<PrimitivePwle>& composite,
        const std::shared_ptr<IVibratorCallback>& callback) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Vibrator::performVendorEffect(
        const VendorEffect& vendorEffect,
        const std::shared_ptr<IVibratorCallback>& callback) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus Vibrator::getFrequencyToOutputAccelerationMap(
        std::vector<FrequencyAccelerationMapEntry>* _aidl_return) {
    // CAP_FREQUENCY_CONTROL is not advertised.  Return an empty map instead
    // of an exception so V3 VibratorInfo probing is tolerant.
    _aidl_return->clear();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getPwleV2PrimitiveDurationMaxMillis(int32_t* _aidl_return) {
    *_aidl_return = 1000;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getPwleV2CompositionSizeMax(int32_t* _aidl_return) {
    *_aidl_return = 16;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::getPwleV2PrimitiveDurationMinMillis(int32_t* _aidl_return) {
    *_aidl_return = 20;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Vibrator::composePwleV2(
        const CompositePwleV2& composite,
        const std::shared_ptr<IVibratorCallback>& callback) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

}  // namespace aidl::android::hardware::vibrator
