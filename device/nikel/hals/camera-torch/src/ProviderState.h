/*
 * Minimal camera provider state shared by the provider and its devices.
 *
 * The only asynchronous state this HAL needs is the framework callback (used
 * for torchModeStatusChange).  CameraService calls setCallback() before it
 * enumerates devices, but keep the callback behind a mutex so a later
 * setCallback() is still observed by an already-created CameraDevice.
 */
#pragma once

#include <memory>
#include <mutex>

#include <aidl/android/hardware/camera/provider/ICameraProviderCallback.h>

namespace nikel {
namespace camera_torch {

struct ProviderState {
    std::mutex lock;
    std::shared_ptr<aidl::android::hardware::camera::provider::ICameraProviderCallback> callback;

    std::shared_ptr<aidl::android::hardware::camera::provider::ICameraProviderCallback>
    getCallback() {
        std::lock_guard<std::mutex> guard(lock);
        return callback;
    }
};

}  // namespace camera_torch
}  // namespace nikel
