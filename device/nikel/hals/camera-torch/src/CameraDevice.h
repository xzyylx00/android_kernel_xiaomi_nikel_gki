/*
 * Torch-only AIDL camera device for nikel.
 *
 * getCameraCharacteristics() reports a back-facing, limited-level camera with
 * a flash unit.  setTorchMode() writes /sys/class/leds/flashlight/brightness
 * and reports the new torch state through the provider callback.  Everything
 * that requires a real camera session is rejected.
 */
#pragma once

#include <memory>
#include <mutex>
#include <string>

#include <aidl/android/hardware/camera/common/CameraResourceCost.h>
#include <aidl/android/hardware/camera/device/BnCameraDevice.h>
#include <aidl/android/hardware/camera/device/CameraMetadata.h>
#include <aidl/android/hardware/camera/device/ICameraDeviceCallback.h>
#include <aidl/android/hardware/camera/device/ICameraDeviceSession.h>
#include <aidl/android/hardware/camera/device/ICameraInjectionSession.h>
#include <aidl/android/hardware/camera/device/StreamConfiguration.h>

#include "ProviderState.h"

namespace nikel {
namespace camera_torch {

class CameraDevice : public aidl::android::hardware::camera::device::BnCameraDevice {
  public:
    explicit CameraDevice(std::shared_ptr<ProviderState> state);
    ~CameraDevice() override = default;

    ndk::ScopedAStatus getCameraCharacteristics(
            aidl::android::hardware::camera::device::CameraMetadata* metadata) override;
    ndk::ScopedAStatus getPhysicalCameraCharacteristics(
            const std::string& physicalCameraId,
            aidl::android::hardware::camera::device::CameraMetadata* metadata) override;
    ndk::ScopedAStatus getResourceCost(
            aidl::android::hardware::camera::common::CameraResourceCost* cost) override;
    ndk::ScopedAStatus isStreamCombinationSupported(
            const aidl::android::hardware::camera::device::StreamConfiguration& streams,
            bool* support) override;
    ndk::ScopedAStatus open(
            const std::shared_ptr<
                    aidl::android::hardware::camera::device::ICameraDeviceCallback>& callback,
            std::shared_ptr<aidl::android::hardware::camera::device::ICameraDeviceSession>*
                    session) override;
    ndk::ScopedAStatus openInjectionSession(
            const std::shared_ptr<
                    aidl::android::hardware::camera::device::ICameraDeviceCallback>& callback,
            std::shared_ptr<aidl::android::hardware::camera::device::ICameraInjectionSession>*
                    session) override;
    ndk::ScopedAStatus setTorchMode(bool on) override;
    ndk::ScopedAStatus turnOnTorchWithStrengthLevel(int32_t strength) override;
    ndk::ScopedAStatus getTorchStrengthLevel(int32_t* strength) override;

  private:
    std::shared_ptr<ProviderState> mState;
    std::mutex mTorchLock;
    bool mTorchOn = false;
};

}  // namespace camera_torch
}  // namespace nikel
