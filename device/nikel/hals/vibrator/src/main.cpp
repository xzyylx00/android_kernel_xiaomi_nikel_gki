// SPDX-License-Identifier: Apache-2.0
/*
 * nikel vibrator service entry point.
 *
 * Registers both AIDL V3 instances used by the Android 15 framework:
 *   android.hardware.vibrator.IVibrator/default
 *   android.hardware.vibrator.IVibratorManager/default
 *
 * The old AOSP example stub registered the same names but had no hardware
 * backend; this binary replaces it at the same instance names.
 */

#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <unistd.h>

#include <cstdlib>
#include <memory>
#include <string>

#include "Log.h"
#include "Vibrator.h"
#include "VibratorManager.h"

using aidl::android::hardware::vibrator::Vibrator;
using aidl::android::hardware::vibrator::VibratorManager;

namespace {

bool addService(const std::shared_ptr<ndk::ICInterface>& service, const std::string& name) {
    for (int attempt = 0; attempt < 50; ++attempt) {
        binder_status_t status =
                AServiceManager_addService(service->asBinder().get(), name.c_str());
        if (status == STATUS_OK) {
            ALOGI("registered %s", name.c_str());
            return true;
        }
        ALOGW("AServiceManager_addService(%s) failed: %d (attempt %d)", name.c_str(), status,
              attempt + 1);
        usleep(100000);
    }
    return false;
}

}  // namespace

int main() {
    ALOGI("nikel vibrator HAL starting (AIDL V3)");

    ABinderProcess_setThreadPoolMaxThreadCount(0);

    auto vibrator = ndk::SharedRefBase::make<Vibrator>();
    auto manager = ndk::SharedRefBase::make<VibratorManager>(vibrator);

    if (!addService(vibrator, Vibrator::makeServiceName("default")) ||
        !addService(manager, VibratorManager::makeServiceName("default"))) {
        ALOGE("failed to register vibrator services");
        return EXIT_FAILURE;
    }

    ABinderProcess_joinThreadPool();
    ALOGE("binder thread pool exited");
    return EXIT_FAILURE;
}
