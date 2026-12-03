/*
 * Torch-only AIDL camera provider for nikel.
 *
 * There is no camera sensor driver on this device, only the MT6797 flashlight
 * LED.  Android 15's Quick Settings flashlight tile uses CameraManager, not
 * the Lights HAL, so this provider advertises a single back-facing camera with
 * ANDROID_FLASH_INFO_AVAILABLE=TRUE.  setTorchMode() is the only operation
 * that touches hardware; camera streaming is intentionally unsupported.
 */
#pragma once

#include <memory>
#include <string>
#include <vector>

#include <aidl/android/hardware/camera/common/VendorTagSection.h>
#include <aidl/android/hardware/camera/device/ICameraDevice.h>
#include <aidl/android/hardware/camera/provider/BnCameraProvider.h>
#include <aidl/android/hardware/camera/provider/CameraIdAndStreamCombination.h>
#include <aidl/android/hardware/camera/provider/ConcurrentCameraIdCombination.h>
#include <aidl/android/hardware/camera/provider/ICameraProviderCallback.h>

#include "ProviderState.h"

namespace nikel {
namespace camera_torch {

class CameraProvider : public aidl::android::hardware::camera::provider::BnCameraProvider {
  public:
    CameraProvider();
    ~CameraProvider() override = default;

    ndk::ScopedAStatus setCallback(
            const std::shared_ptr<
                    aidl::android::hardware::camera::provider::ICameraProviderCallback>&
                    callback) override;
    ndk::ScopedAStatus getVendorTags(
            std::vector<aidl::android::hardware::camera::common::VendorTagSection>* tags) override;
    ndk::ScopedAStatus getCameraIdList(std::vector<std::string>* cameraIds) override;
    ndk::ScopedAStatus getCameraDeviceInterface(
            const std::string& cameraDeviceName,
            std::shared_ptr<aidl::android::hardware::camera::device::ICameraDevice>* device) override;
    ndk::ScopedAStatus notifyDeviceStateChange(int64_t deviceState) override;
    ndk::ScopedAStatus getConcurrentCameraIds(
            std::vector<
                    aidl::android::hardware::camera::provider::ConcurrentCameraIdCombination>*
                    concurrentCameraIds) override;
    ndk::ScopedAStatus isConcurrentStreamCombinationSupported(
            const std::vector<
                    aidl::android::hardware::camera::provider::CameraIdAndStreamCombination>&
                    configs,
            bool* support) override;

  private:
    std::shared_ptr<ProviderState> mState;
};

}  // namespace camera_torch
}  // namespace nikel
