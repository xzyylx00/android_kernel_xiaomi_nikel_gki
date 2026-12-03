/*
 * Copyright (C) 2026 The nikel-gki project
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Small on-device client for android.hardware.sensors.ISensors/default.
 *
 * It does not use sensorservice: it binds the HAL directly, creates the Event
 * FMQ and Wake Lock FMQ, calls initialize(), activates a few sensors and reads
 * events from the FMQ.  This isolates HAL correctness from the framework's
 * VINTF/binding path.
 */

#include <aidl/android/hardware/common/fmq/MQDescriptor.h>
#include <aidl/android/hardware/common/fmq/SynchronizedReadWrite.h>
#include <aidl/android/hardware/sensors/BnSensorsCallback.h>
#include <aidl/android/hardware/sensors/Event.h>
#include <aidl/android/hardware/sensors/ISensors.h>
#include <aidl/android/hardware/sensors/SensorInfo.h>
#include <aidl/android/hardware/sensors/SensorType.h>

#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <fmq/AidlMessageQueue.h>
#include <fmq/EventFlag.h>
#include <log/log.h>

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <vector>

using aidl::android::hardware::common::fmq::SynchronizedReadWrite;
using aidl::android::hardware::sensors::BnSensorsCallback;
using aidl::android::hardware::sensors::Event;
using aidl::android::hardware::sensors::ISensors;
using aidl::android::hardware::sensors::SensorInfo;
using aidl::android::hardware::sensors::SensorType;
using android::AidlMessageQueue;
using android::hardware::EventFlag;
using ndk::ScopedAStatus;

namespace {

constexpr size_t kEventQueueSize = 1024;
constexpr size_t kWakeLockQueueSize = 64;
constexpr int kTargetEventsPerSensor = 5;

class Callback final : public BnSensorsCallback {
  public:
    ScopedAStatus onDynamicSensorsConnected(
            const std::vector<SensorInfo>& /* sensorInfos */) override {
        return ScopedAStatus::ok();
    }
    ScopedAStatus onDynamicSensorsDisconnected(
            const std::vector<int32_t>& /* sensorHandles */) override {
        return ScopedAStatus::ok();
    }
};

const char* TypeName(SensorType type) {
    switch (type) {
        case SensorType::ACCELEROMETER:
            return "accel";
        case SensorType::MAGNETIC_FIELD:
            return "mag";
        case SensorType::GYROSCOPE:
            return "gyro";
        case SensorType::LIGHT:
            return "light";
        case SensorType::PROXIMITY:
            return "prox";
        case SensorType::AMBIENT_TEMPERATURE:
            return "temp";
        default:
            return "other";
    }
}

int64_t NowNs() {
    struct timespec ts {};
    clock_gettime(CLOCK_BOOTTIME, &ts);
    return static_cast<int64_t>(ts.tv_sec) * 1'000'000'000LL + ts.tv_nsec;
}

}  // namespace

int main(int argc, char** argv) {
    const int seconds = argc > 1 ? std::atoi(argv[1]) : 8;
    const int64_t deadline = NowNs() + (seconds > 0 ? seconds : 8) * 1'000'000'000LL;

    ABinderProcess_setThreadPoolMaxThreadCount(1);
    ABinderProcess_startThreadPool();

    const std::string instance = "android.hardware.sensors.ISensors/default";
    ndk::SpAIBinder binder(AServiceManager_getService(instance.c_str()));
    if (binder.get() == nullptr) {
        ALOGE("smoke: %s is not registered", instance.c_str());
        return 1;
    }

    std::shared_ptr<ISensors> service = ISensors::fromBinder(binder);
    if (service == nullptr) {
        ALOGE("smoke: failed to cast %s to ISensors", instance.c_str());
        return 1;
    }

    int32_t version = 0;
    std::string hash;
    if (service->getInterfaceVersion(&version).isOk()) {
        printf("smoke: interface version %d\n", version);
    }
    if (service->getInterfaceHash(&hash).isOk()) {
        printf("smoke: interface hash %s\n", hash.c_str());
    }

    std::vector<SensorInfo> sensors;
    ScopedAStatus status = service->getSensorsList(&sensors);
    if (!status.isOk()) {
        ALOGE("smoke: getSensorsList failed: %s", status.getDescription().c_str());
        return 1;
    }
    printf("smoke: %zu sensors\n", sensors.size());
    std::map<int32_t, SensorInfo> by_handle;
    for (const SensorInfo& info : sensors) {
        by_handle[info.sensorHandle] = info;
        printf("  handle=%d type=%s(%d) name=%s max=%g res=%g minDelayUs=%d flags=0x%x\n",
               info.sensorHandle, TypeName(info.type), static_cast<int32_t>(info.type),
               info.name.c_str(), info.maxRange, info.resolution, info.minDelayUs, info.flags);
    }

    AidlMessageQueue<Event, SynchronizedReadWrite> event_queue(kEventQueueSize,
                                                               true /* event flag word */);
    AidlMessageQueue<int32_t, SynchronizedReadWrite> wake_queue(kWakeLockQueueSize,
                                                                true /* event flag word */);
    if (!event_queue.isValid() || !wake_queue.isValid()) {
        ALOGE("smoke: failed to create local FMQs");
        return 1;
    }

    EventFlag* event_flag = nullptr;
    if (EventFlag::createEventFlag(event_queue.getEventFlagWord(), &event_flag) != 0 ||
        event_flag == nullptr) {
        ALOGE("smoke: failed to create EventFlag");
        return 1;
    }

    auto callback = ndk::SharedRefBase::make<Callback>();
    status = service->initialize(event_queue.dupeDesc(), wake_queue.dupeDesc(), callback);
    if (!status.isOk()) {
        ALOGE("smoke: initialize failed: %s", status.getDescription().c_str());
        EventFlag::deleteEventFlag(&event_flag);
        return 1;
    }

    // Activate the sensors named in the plan.  Sampling periods are the
    // minimums advertised by the HAL.
    const int32_t wanted[] = {1 /* accel */, 2 /* mag */, 4 /* light */, 5 /* prox */,
                              6 /* temp */};
    for (int32_t handle : wanted) {
        auto it = by_handle.find(handle);
        if (it == by_handle.end()) {
            printf("smoke: handle %d not present, skipping\n", handle);
            continue;
        }
        int64_t period_ns = static_cast<int64_t>(it->second.minDelayUs) * 1000LL;
        if (it->second.minDelayUs == 0) {
            period_ns = 100'000'000LL;
        }
        ScopedAStatus batch = service->batch(handle, period_ns, 0);
        ScopedAStatus activate = service->activate(handle, true);
        printf("smoke: handle %d batch=%s activate=%s\n", handle,
               batch.isOk() ? "ok" : batch.getDescription().c_str(),
               activate.isOk() ? "ok" : activate.getDescription().c_str());
    }

    std::map<int32_t, int> counts;
    int total = 0;
    while (NowNs() < deadline) {
        uint32_t flag_state = 0;
        const android::status_t wait_status = event_flag->wait(1u << 0, &flag_state,
                                                      500'000'000LL /* 0.5 s */);
        if (wait_status != 0) {
            continue;
        }
        Event event;
        while (event_queue.read(&event)) {
            ++total;
            counts[event.sensorHandle]++;
            switch (event.sensorType) {
                case SensorType::ACCELEROMETER:
                case SensorType::MAGNETIC_FIELD:
                case SensorType::GYROSCOPE: {
                    const auto& vec = event.payload.get<Event::EventPayload::Tag::vec3>();
                    printf("smoke: t=%" PRId64 " h=%d %s x=%g y=%g z=%g status=%d\n",
                           event.timestamp, event.sensorHandle,
                           TypeName(event.sensorType), vec.x, vec.y, vec.z,
                           static_cast<int>(vec.status));
                    break;
                }
                case SensorType::LIGHT:
                case SensorType::PROXIMITY:
                case SensorType::AMBIENT_TEMPERATURE: {
                    const float value = event.payload.get<Event::EventPayload::Tag::scalar>();
                    printf("smoke: t=%" PRId64 " h=%d %s value=%g\n", event.timestamp,
                           event.sensorHandle, TypeName(event.sensorType), value);
                    break;
                }
                case SensorType::META_DATA:
                    printf("smoke: t=%" PRId64 " h=%d flush-complete\n", event.timestamp,
                           event.sensorHandle);
                    break;
                default:
                    printf("smoke: t=%" PRId64 " h=%d type=%d\n", event.timestamp,
                           event.sensorHandle, static_cast<int32_t>(event.sensorType));
                    break;
            }
        }
        bool done = true;
        for (int32_t handle : wanted) {
            if (by_handle.count(handle) != 0 && counts[handle] < kTargetEventsPerSensor) {
                done = false;
                break;
            }
        }
        if (done) {
            break;
        }
    }

    for (int32_t handle : wanted) {
        if (by_handle.count(handle) != 0) {
            service->activate(handle, false);
        }
    }

    printf("smoke: received %d events", total);
    for (const auto& entry : counts) {
        printf(" h%d=%d", entry.first, entry.second);
    }
    printf("\n");

    EventFlag::deleteEventFlag(&event_flag);
    return total > 0 ? 0 : 2;
}
