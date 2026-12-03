// SPDX-License-Identifier: Apache-2.0
/*
 * nikel AIDL vibrator HAL: the hardware is the MT6351 PMIC driver exposed as
 * /sys/class/timed_output/vibrator/enable.  A positive write is a duration in
 * milliseconds; the kernel timer switches the motor off.  There is no
 * amplitude or frequency control in the kernel interface, so those
 * capabilities are deliberately not advertised.
 */

#pragma once

#include <aidl/android/hardware/vibrator/BnVibrator.h>

#include <cstdint>
#include <memory>
#include <mutex>

namespace aidl::android::hardware::vibrator {

class Vibrator : public BnVibrator {
  public:
    Vibrator();

    ndk::ScopedAStatus getCapabilities(int32_t* _aidl_return) override;
    ndk::ScopedAStatus off() override;
    ndk::ScopedAStatus on(int32_t timeoutMs,
                          const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus perform(Effect effect, EffectStrength strength,
                               const std::shared_ptr<IVibratorCallback>& callback,
                               int32_t* _aidl_return) override;
    ndk::ScopedAStatus getSupportedEffects(std::vector<Effect>* _aidl_return) override;
    ndk::ScopedAStatus setAmplitude(float amplitude) override;
    ndk::ScopedAStatus setExternalControl(bool enabled) override;
    ndk::ScopedAStatus getCompositionDelayMax(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getCompositionSizeMax(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getSupportedPrimitives(
            std::vector<CompositePrimitive>* _aidl_return) override;
    ndk::ScopedAStatus getPrimitiveDuration(CompositePrimitive primitive,
                                            int32_t* _aidl_return) override;
    ndk::ScopedAStatus compose(const std::vector<CompositeEffect>& composite,
                               const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus getSupportedAlwaysOnEffects(std::vector<Effect>* _aidl_return) override;
    ndk::ScopedAStatus alwaysOnEnable(int32_t id, Effect effect, EffectStrength strength) override;
    ndk::ScopedAStatus alwaysOnDisable(int32_t id) override;
    ndk::ScopedAStatus getResonantFrequency(float* _aidl_return) override;
    ndk::ScopedAStatus getQFactor(float* _aidl_return) override;
    ndk::ScopedAStatus getFrequencyResolution(float* _aidl_return) override;
    ndk::ScopedAStatus getFrequencyMinimum(float* _aidl_return) override;
    ndk::ScopedAStatus getBandwidthAmplitudeMap(std::vector<float>* _aidl_return) override;
    ndk::ScopedAStatus getPwlePrimitiveDurationMax(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getPwleCompositionSizeMax(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getSupportedBraking(std::vector<Braking>* _aidl_return) override;
    ndk::ScopedAStatus composePwle(const std::vector<PrimitivePwle>& composite,
                                   const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus performVendorEffect(
            const VendorEffect& vendorEffect,
            const std::shared_ptr<IVibratorCallback>& callback) override;
    ndk::ScopedAStatus getFrequencyToOutputAccelerationMap(
            std::vector<FrequencyAccelerationMapEntry>* _aidl_return) override;
    ndk::ScopedAStatus getPwleV2PrimitiveDurationMaxMillis(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getPwleV2CompositionSizeMax(int32_t* _aidl_return) override;
    ndk::ScopedAStatus getPwleV2PrimitiveDurationMinMillis(int32_t* _aidl_return) override;
    ndk::ScopedAStatus composePwleV2(const CompositePwleV2& composite,
                                     const std::shared_ptr<IVibratorCallback>& callback) override;

  private:
    static constexpr const char* kEnablePath =
            "/sys/class/timed_output/vibrator/enable";
    // The nikel_vibrator driver clamps a single enable write to 10 seconds.
    // Longer requests are split into <=10 s chunks by the worker thread.
    static constexpr int32_t kMaxSingleWriteMs = 10000;
    static constexpr int32_t kCompositionDelayMaxMs = 1000;
    static constexpr int32_t kCompositionSizeMax = 256;
    static constexpr int32_t kPrimitiveDurationMs = 100;

    bool writeEnableLocked(int32_t durationMs);
    bool dispatchVibrate(int32_t timeoutMs,
                         const std::shared_ptr<IVibratorCallback>& callback);
    void stopLocked();
    void notifyComplete(const std::shared_ptr<IVibratorCallback>& callback);

    std::mutex mMutex;
    uint64_t mGeneration = 0;
    std::shared_ptr<IVibratorCallback> mCallback;
    int32_t mCapabilities = 0;
    float mAmplitude = 1.0f;
};

}  // namespace aidl::android::hardware::vibrator
