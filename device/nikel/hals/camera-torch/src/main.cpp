#include <android/binder_manager.h>
#include <android/binder_process.h>
#include "CameraProvider.h"
#include "Log.h"

int main() {
    using nikel::camera_torch::CameraProvider;

    auto provider = ndk::SharedRefBase::make<CameraProvider>();
    if (!provider) {
        ALOGE("torch camera provider: failed to allocate provider");
        return 1;
    }

    constexpr char kServiceName[] =
            "android.hardware.camera.provider.ICameraProvider/internal/0";
    const binder_exception_t status =
            AServiceManager_addService(provider->asBinder().get(), kServiceName);
    if (status != EX_NONE) {
        ALOGE("torch camera provider: cannot register %s: %d", kServiceName, status);
        return 1;
    }

    ALOGI("torch camera provider: registered %s", kServiceName);
    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_joinThreadPool();
    return 0;
}
