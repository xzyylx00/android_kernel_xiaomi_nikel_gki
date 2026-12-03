// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <aidl/android/hardware/vibrator/BnVibratorManager.h>

#include <memory>
#include <mutex>

#include "Vibrator.h"

namespace aidl::android::hardware::vibrator {

class VibratorManager : public BnVibratorManager {
  public:
    explicit VibratorManager(std::shared_ptr<Vibrator> vibrator);

    ndk::ScopedAStatus getCapabilities(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getVibratorIds(std::vector<int32_t>* _aidl_return) override;
    ndk::ScopedAStatus getVibrator(int32_t vibratorId,
                                   std::shared_ptr<IVibrator>* _aidl_return) override;
    ndk::ScopedAStatus prepareSynced(const std::vector<int32_t>& vibratorIds) override;
    ndk::ScopedAStatus triggerSynced(
            const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus cancelSynced() override;
    ndk::ScopedAStatus startSession(
            const std::vector<int32_t>& vibratorIds, const VibrationSessionConfig& config,
            const std::shared_ptr<IVibratorCallback>& callback,
            std::shared_ptr<IVibrationSession>* _aidl_return) override;
    ndk::ScopedAStatus clearSessions() override;

  private:
    static constexpr int32_t kDefaultVibratorId = 1;

    std::shared_ptr<Vibrator> mVibrator;
    int32_t mCapabilities = 0;
    std::mutex mMutex;
};

}  // namespace aidl::android::hardware::vibrator
