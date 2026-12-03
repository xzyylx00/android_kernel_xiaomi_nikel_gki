/*
 * Copyright (C) 2026 The nikel-gki project
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "Sensors.h"

#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <log/log.h>

#include <string>

int main() {
    ABinderProcess_setThreadPoolMaxThreadCount(4);

    auto sensors = ndk::SharedRefBase::make<aidl::android::hardware::sensors::Sensors>();
    if (sensors == nullptr) {
        ALOGE("sensors: failed to allocate ISensors implementation");
        return 1;
    }

    const std::string instance =
            std::string(aidl::android::hardware::sensors::ISensors::descriptor) + "/default";
    binder_status_t status = AServiceManager_addService(sensors->asBinder().get(),
                                                        instance.c_str());
    if (status != STATUS_OK) {
        // With a VINTF-stable AIDL interface servicemanager rejects services
        // that are not in the device manifest.  The manifest fragment in
        // /vendor/etc/vintf/manifest/ must be present when servicemanager
        // starts (i.e. at boot) for runtime registration to succeed.
        ALOGE("sensors: AServiceManager_addService(%s) failed: %d", instance.c_str(), status);
        return 1;
    }

    ALOGI("sensors: registered %s", instance.c_str());
    ABinderProcess_joinThreadPool();
    return 0;
}
