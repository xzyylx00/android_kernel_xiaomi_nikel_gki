#include "CameraProvider.h"

#include <android/binder_auto_utils.h>

#include <aidl/android/hardware/camera/common/Status.h>

#include "CameraDevice.h"
#include "Log.h"

namespace nikel {
namespace camera_torch {
namespace {

// CameraService treats the first back-facing internal camera as id 0, and the
// device name must match the AIDL major/minor version of the interface.
constexpr char kCameraId[] = "device@1.1/internal/0";

ndk::ScopedAStatus illegalArgument() {
    return ndk::ScopedAStatus::fromServiceSpecificError(
            static_cast<int32_t>(aidl::android::hardware::camera::common::Status::ILLEGAL_ARGUMENT));
}

}  // namespace

CameraProvider::CameraProvider() : mState(std::make_shared<ProviderState>()) {}

ndk::ScopedAStatus CameraProvider::setCallback(
        const std::shared_ptr<
                aidl::android::hardware::camera::provider::ICameraProviderCallback>& callback) {
    if (!callback) {
        return illegalArgument();
    }
    {
        std::lock_guard<std::mutex> guard(mState->lock);
        mState->callback = callback;
    }
    ALOGI("torch camera provider: callback registered");
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CameraProvider::getVendorTags(
        std::vector<aidl::android::hardware::camera::common::VendorTagSection>* tags) {
    tags->clear();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CameraProvider::getCameraIdList(std::vector<std::string>* cameraIds) {
    cameraIds->clear();
    cameraIds->emplace_back(kCameraId);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CameraProvider::getCameraDeviceInterface(
        const std::string& cameraDeviceName,
        std::shared_ptr<aidl::android::hardware::camera::device::ICameraDevice>* device) {
    if (cameraDeviceName != kCameraId) {
        ALOGE("torch camera provider: unknown camera id '%s'", cameraDeviceName.c_str());
        return illegalArgument();
    }

    auto camera = ndk::SharedRefBase::make<CameraDevice>(mState);
    if (!camera) {
        return ndk::ScopedAStatus::fromServiceSpecificError(
                static_cast<int32_t>(
                        aidl::android::hardware::camera::common::Status::INTERNAL_ERROR));
    }
    *device = std::move(camera);
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CameraProvider::notifyDeviceStateChange(int64_t /*deviceState*/) {
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CameraProvider::getConcurrentCameraIds(
        std::vector<aidl::android::hardware::camera::provider::ConcurrentCameraIdCombination>*
                concurrentCameraIds) {
    concurrentCameraIds->clear();
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus CameraProvider::isConcurrentStreamCombinationSupported(
        const std::vector<
                aidl::android::hardware::camera::provider::CameraIdAndStreamCombination>&
        /*configs*/,
        bool* support) {
    *support = false;
    return ndk::ScopedAStatus::ok();
}

}  // namespace camera_torch
}  // namespace nikel
