/*
 * Copyright (C) 2026 The nikel-gki project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <aidl/android/hardware/common/fmq/MQDescriptor.h>
#include <aidl/android/hardware/common/fmq/SynchronizedReadWrite.h>
#include <aidl/android/hardware/sensors/BnSensors.h>
#include <aidl/android/hardware/sensors/Event.h>
#include <aidl/android/hardware/sensors/ISensorsCallback.h>
#include <aidl/android/hardware/sensors/SensorInfo.h>
#include <aidl/android/hardware/sensors/SensorType.h>

#include <android/binder_auto_utils.h>
#include <fmq/AidlMessageQueue.h>
#include <fmq/EventFlag.h>

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <thread>

#include "IioSensor.h"

namespace aidl {
namespace android {
namespace hardware {
namespace sensors {

class Sensors : public BnSensors {
  public:
    Sensors();
    ~Sensors() override;

    ndk::ScopedAStatus activate(int32_t sensorHandle, bool enabled) override;
    ndk::ScopedAStatus batch(int32_t sensorHandle, int64_t samplingPeriodNs,
                             int64_t maxReportLatencyNs) override;
    ndk::ScopedAStatus configDirectReport(int32_t sensorHandle, int32_t channelHandle,
                                          ISensors::RateLevel rate,
                                          int32_t* _aidl_return) override;
    ndk::ScopedAStatus flush(int32_t sensorHandle) override;
    ndk::ScopedAStatus getSensorsList(std::vector<SensorInfo>* _aidl_return) override;
    ndk::ScopedAStatus initialize(
            const ::aidl::android::hardware::common::fmq::MQDescriptor<
                    Event, ::aidl::android::hardware::common::fmq::SynchronizedReadWrite>&
                    eventQueueDescriptor,
            const ::aidl::android::hardware::common::fmq::MQDescriptor<
                    int32_t, ::aidl::android::hardware::common::fmq::SynchronizedReadWrite>&
                    wakeLockDescriptor,
            const std::shared_ptr<ISensorsCallback>& sensorsCallback) override;
    ndk::ScopedAStatus injectSensorData(const Event& event) override;
    ndk::ScopedAStatus registerDirectChannel(const ISensors::SharedMemInfo& mem,
                                             int32_t* _aidl_return) override;
    ndk::ScopedAStatus setOperationMode(ISensors::OperationMode mode) override;
    ndk::ScopedAStatus unregisterDirectChannel(int32_t channelHandle) override;

  private:
    using EventQueue = ::android::AidlMessageQueue<
            Event, ::aidl::android::hardware::common::fmq::SynchronizedReadWrite>;
    using WakeLockQueue = ::android::AidlMessageQueue<
            int32_t, ::aidl::android::hardware::common::fmq::SynchronizedReadWrite>;

    struct SensorState {
        SensorInfo info;
        nikel::sensors::IioKind kind;
        std::unique_ptr<nikel::sensors::IioSensor> iio;
        bool active = false;
        int64_t period_ns = 100'000'000;
        int64_t next_ns = 0;
        bool have_last = false;
        float last_value = 0.0f;
    };

    void AddSensor(int32_t handle, const SensorInfo& info, nikel::sensors::IioKind kind,
                   int64_t default_period_ns);
    void PollLoop();
    void StopPollThread();
    void PostEvent(const Event& event);
    bool BuildEvent(const SensorState& state, const nikel::sensors::IioReading& reading,
                    int64_t timestamp_ns, Event* event, float* value_out) const;
    static bool IsOnChange(const SensorInfo& info);
    static int64_t NowNs();
    static void OnCallbackBinderDied(void* cookie);

    std::mutex lock_;
    std::condition_variable wake_cv_;
    bool running_ = false;
    std::thread poll_thread_;
    std::map<int32_t, SensorState> sensors_;

    std::mutex queue_lock_;
    std::unique_ptr<EventQueue> event_queue_;
    std::unique_ptr<WakeLockQueue> wake_lock_queue_;
    ::android::hardware::EventFlag* event_flag_ = nullptr;

    std::shared_ptr<ISensorsCallback> callback_;
    ndk::ScopedAIBinder_DeathRecipient death_recipient_;
    uint64_t dropped_events_ = 0;
};

}  // namespace sensors
}  // namespace hardware
}  // namespace android
}  // namespace aidl
