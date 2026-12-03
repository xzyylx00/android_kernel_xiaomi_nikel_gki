// SPDX-License-Identifier: Apache-2.0
/*
 * nikel IVibratorManager.  There is exactly one PMIC vibrator.  The kernel
 * backend cannot defer or synchronise a prepared vibration, so only the
 * single-vibrator discovery path is implemented.
 */

#include "VibratorManager.h"

#include "Log.h"

namespace aidl::android::hardware::vibrator {

VibratorManager::VibratorManager(std::shared_ptr<Vibrator> vibrator)
    : mVibrator(std::move(vibrator)) {}

ndk::ScopedAStatus VibratorManager::getCapabilities(int32_t* _aidl_return) {
    std::lock_guard lock(mMutex);
    *_aidl_return = mCapabilities;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus VibratorManager::getVibratorIds(std::vector<int32_t>* _aidl_return) {
    *_aidl_return = {kDefaultVibratorId};
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus VibratorManager::getVibrator(int32_t vibratorId,
                                                std::shared_ptr<IVibrator>* _aidl_return) {
    if (vibratorId != kDefaultVibratorId) {
        *_aidl_return = nullptr;
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    *_aidl_return = mVibrator;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus VibratorManager::prepareSynced(const std::vector<int32_t>& vibratorIds) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus VibratorManager::triggerSynced(
        const std::shared_ptr<IVibratorCallback>& callback) {
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus VibratorManager::cancelSynced() {
    // No prepared vibration can exist because prepareSynced is unsupported.
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus VibratorManager::startSession(
        const std::vector<int32_t>& vibratorIds, const VibrationSessionConfig& config,
        const std::shared_ptr<IVibratorCallback>& callback,
        std::shared_ptr<IVibrationSession>* _aidl_return) {
    *_aidl_return = nullptr;
    return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
}

ndk::ScopedAStatus VibratorManager::clearSessions() {
    return ndk::ScopedAStatus::ok();
}

}  // namespace aidl::android::hardware::vibrator
