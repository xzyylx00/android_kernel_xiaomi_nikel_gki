/*
 * nikel lights HAL - service entry point.
 *
 * Registers android.hardware.light.ILights/default (AIDL v2).  The production
 * binary is compiled with VINTF stability and must be declared in the device
 * manifest; init starts it at boot.  See README.md for the runtime test binary.
 */
#include <android/binder_manager.h>
#include <android/binder_process.h>
#include <android/log.h>
#include <android/binder_status.h>

#include <unistd.h>

#include <cstdio>
#include <cstring>
#include <string>

#include "Lights.h"

#define LOG_TAG "nikel-lights"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using aidl::android::hardware::light::ILights;

namespace {

void Usage(const char* argv0) {
    fprintf(stderr,
            "usage: %s [--without-camera] [--help]\n"
            "\n"
            "  --without-camera  do not advertise the CAMERA light\n"
            "                    (default: CAMERA -> LM3643 torch)\n",
            argv0);
}

}  // namespace

int main(int argc, char** argv) {
    bool cameraLed = true;
    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--without-camera") == 0) {
            cameraLed = false;
        } else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) {
            Usage(argv[0]);
            return 0;
        } else {
            fprintf(stderr, "unknown argument: %s\n", argv[i]);
            Usage(argv[0]);
            return 2;
        }
    }

    LOGI("starting ILights v%d (pid=%d, cameraLed=%d)", ILights::version, getpid(),
         cameraLed ? 1 : 0);

    auto lights = ndk::SharedRefBase::make<nikel::lights::Lights>(cameraLed);
    if (lights == nullptr) {
        LOGE("failed to allocate Lights implementation");
        return 1;
    }

    const std::string instance = std::string(ILights::descriptor) + "/default";
    ndk::SpAIBinder binder = lights->asBinder();
    binder_exception_t status = AServiceManager_addService(binder.get(), instance.c_str());
    if (status != EX_NONE) {
        LOGE("AServiceManager_addService(%s) failed: %d", instance.c_str(), status);
        LOGE("a vintf-stable AIDL service must be declared in the device manifest "
             "before servicemanager starts; use the -runtime binary for an "
             "unrebooted device");
        return 1;
    }
    LOGI("registered %s", instance.c_str());

    // A small pool is enough: LED operations are serialized by the mutex in
    // Lights and sysfs writes are cheap.
    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_startThreadPool();
    ABinderProcess_joinThreadPool();

    LOGE("binder thread pool exited unexpectedly");
    return 1;
}
