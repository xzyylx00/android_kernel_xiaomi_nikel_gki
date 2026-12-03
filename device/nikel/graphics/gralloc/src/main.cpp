/*
 * nikel AIDL graphics allocator service entry point.
 *
 * Registers android.hardware.graphics.allocator.IAllocator/default and joins
 * the binder thread pool.  VINTF declaration lives in the vendor manifest.
 */

#include <android/binder_manager.h>
#include <android/binder_process.h>

#include <android/log.h>
#include <cstdlib>
#include <memory>
#include <string>

#include "allocator.h"

#define LOG_TAG "nikel-gralloc"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using aidl::android::hardware::graphics::allocator::impl::Allocator;

int main(int /*argc*/, char** /*argv*/) {
    LOGI("nikel gralloc allocator (AIDL V2, dma_heap) starting");

    std::shared_ptr<Allocator> allocator = ndk::SharedRefBase::make<Allocator>();
    if (!allocator) {
        LOGE("failed to create Allocator");
        return EXIT_FAILURE;
    }

    const std::string instance =
            std::string(Allocator::descriptor) + "/default";
    binder_status_t status = AServiceManager_addService(allocator->asBinder().get(),
                                                        instance.c_str());
    if (status != STATUS_OK) {
        LOGE("AServiceManager_addService(%s) failed: %d", instance.c_str(), status);
        return EXIT_FAILURE;
    }

    LOGI("registered %s", instance.c_str());
    ABinderProcess_setThreadPoolMaxThreadCount(4);
    ABinderProcess_startThreadPool();
    ABinderProcess_joinThreadPool();
    return EXIT_FAILURE;
}
