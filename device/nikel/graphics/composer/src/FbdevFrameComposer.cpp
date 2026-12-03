/*
 * Copyright (C) 2026 The nikel project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "FbdevFrameComposer.h"

#include <sys/mman.h>
#include <unistd.h>

#include <linux/dma-buf.h>
#include <sys/ioctl.h>

#include <algorithm>
#include <cerrno>
#include <cstring>

#include <sync/sync.h>

#include "Display.h"
#include "Layer.h"
#include "Time.h"

namespace aidl::android::hardware::graphics::composer3::impl {

namespace {

inline uint32_t SwapRedBlue(uint32_t v) {
    return (v & 0xFF00FF00u) | ((v & 0x00FF0000u) >> 16) | ((v & 0x000000FFu) << 16);
}

}  // namespace

FbdevFrameComposer::~FbdevFrameComposer() {
    std::lock_guard<std::mutex> lock(mMutex);
    FbdevClose(&mFbdev);
}

HWC3::Error FbdevFrameComposer::init() {
    std::lock_guard<std::mutex> lock(mMutex);
    ALOGI("%s: opening /dev/fb0 for client-composition presentation", __FUNCTION__);
    return FbdevOpen(&mFbdev, /*map=*/true);
}

HWC3::Error FbdevFrameComposer::registerOnHotplugCallback(const HotplugCallback& cb) {
    std::lock_guard<std::mutex> lock(mMutex);
    mHotplugCallback = cb;
    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::unregisterOnHotplugCallback() {
    std::lock_guard<std::mutex> lock(mMutex);
    mHotplugCallback = nullptr;
    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::onDisplayCreate(Display* display) {
    ALOGI("%s: display:%" PRId64, __FUNCTION__, display->getId());
    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::onDisplayDestroy(Display* display) {
    ALOGI("%s: display:%" PRId64, __FUNCTION__, display->getId());
    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::onDisplayClientTargetSet(Display* display) {
    DEBUG_LOG("%s: display:%" PRId64, __FUNCTION__, display->getId());
    // The target is mapped and copied synchronously in presentDisplay(), so
    // there is nothing to pin here.
    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::validateDisplay(Display* display, DisplayChanges* outChanges) {
    const std::vector<Layer*>& layers = display->getOrderedLayers();
    size_t forced = 0;

    for (Layer* layer : layers) {
        if (layer->getCompositionType() != Composition::CLIENT) {
            outChanges->addLayerCompositionChange(display->getId(), layer->getId(),
                                                  Composition::CLIENT);
            ++forced;
        }
    }

    if (forced > 0) {
        DEBUG_LOG("%s: display:%" PRId64 " forced %zu layer(s) to CLIENT", __FUNCTION__,
                  display->getId(), forced);
    }
    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::presentDisplay(
    Display* display, ::android::base::unique_fd* outDisplayFence,
    std::unordered_map<int64_t, ::android::base::unique_fd>* outLayerFences) {
    // No present fence: the service advertises
    // Capability::PRESENT_FENCE_IS_NOT_RELIABLE.  Buffers are ready for reuse
    // as soon as this call returns because the copy below is synchronous.
    outDisplayFence->reset();
    outLayerFences->clear();

    return presentClientTarget(display);
}

HWC3::Error FbdevFrameComposer::presentClientTarget(Display* display) {
    std::lock_guard<std::mutex> lock(mMutex);

    if (mFbdev.map == nullptr) {
        ALOGE("%s: /dev/fb0 is not mapped", __FUNCTION__);
        return HWC3::Error::NoResources;
    }
    if (mFbdev.bpp != 32) {
        ALOGE("%s: unsupported fb0 bpp:%u (need 32)", __FUNCTION__, mFbdev.bpp);
        return HWC3::Error::Unsupported;
    }

    FencedBuffer& clientTarget = display->getClientTarget();

    ::android::base::unique_fd fence = clientTarget.getFence();
    if (fence.ok()) {
        // 1 second is generous; a hung producer should not wedge the HAL.
        int err;
        do {
            err = sync_wait(fence.get(), 1000);
        } while (err < 0 && errno == EINTR);
        if (err < 0) {
            ALOGE("%s: sync_wait on client target failed: %s", __FUNCTION__, strerror(errno));
            return HWC3::Error::NoResources;
        }
        if (err == 0) {
            ALOGE("%s: timeout waiting for client target acquire fence", __FUNCTION__);
            return HWC3::Error::NoResources;
        }
    }

    buffer_handle_t handle = clientTarget.getBuffer();
    if (handle == nullptr) {
        // Nothing has been composed yet (e.g. power-on); not an error.
        return HWC3::Error::None;
    }

    FbdevGuestBuffer guest;
    if (!FbdevParseGuestBuffer(handle, mFbdev.width, mFbdev.height, &guest)) {
        return HWC3::Error::BadParameter;
    }

    // RGBA_8888 and RGBX_8888 are the only 4-byte formats the fb0 blit
    // supports.  Anything else would silently produce wrong colours.
    if (guest.pixelFormat != 1 /*RGBA_8888*/ && guest.pixelFormat != 2 /*RGBX_8888*/ &&
        guest.geometryFromHandle) {
        ALOGE("%s: unsupported client target PixelFormat %u", __FUNCTION__, guest.pixelFormat);
        return HWC3::Error::Unsupported;
    }

    const size_t mapLength = static_cast<size_t>(guest.strideBytes) * guest.height;
    void* src = mmap(nullptr, mapLength, PROT_READ, MAP_SHARED, guest.fd, 0);
    if (src == MAP_FAILED) {
        ALOGE("%s: mmap client target fd=%d (%zu bytes) failed: %s", __FUNCTION__, guest.fd,
              mapLength, strerror(errno));
        return HWC3::Error::NoResources;
    }

    // Invalidate the CPU cache for the dma-buf before reading.  Some heaps do
    // not implement the ioctl; ignore ENOTTY/EINVAL in that case.
    struct dma_buf_sync sync = {};
    sync.flags = DMA_BUF_SYNC_START | DMA_BUF_SYNC_READ;
    (void)ioctl(guest.fd, DMA_BUF_IOCTL_SYNC, &sync);

    const uint32_t copyWidth = std::min(guest.width, mFbdev.width);
    const uint32_t copyHeight = std::min(guest.height, mFbdev.height);
    const size_t srcStridePx = guest.strideBytes / 4;
    const size_t dstStridePx = mFbdev.stride / 4;

    const auto* srcPx = static_cast<const uint32_t*>(src);
    auto* dstPx = reinterpret_cast<uint32_t*>(mFbdev.map);
    for (uint32_t y = 0; y < copyHeight; ++y) {
        const uint32_t* s = srcPx + static_cast<size_t>(y) * srcStridePx;
        uint32_t* d = dstPx + static_cast<size_t>(y) * dstStridePx;
        for (uint32_t x = 0; x < copyWidth; ++x) {
            d[x] = SwapRedBlue(s[x]);
        }
    }

    munmap(src, mapLength);

    sync.flags = DMA_BUF_SYNC_END | DMA_BUF_SYNC_READ;
    (void)ioctl(guest.fd, DMA_BUF_IOCTL_SYNC, &sync);

    if (++mFrameCount == 1 || (mFrameCount % 300) == 0) {
        ALOGI("%s: presented frame %" PRIu64 " (%ux%u from %ux%u, stride %u/%u)", __FUNCTION__,
              mFrameCount, copyWidth, copyHeight, guest.width, guest.height, guest.strideBytes,
              mFbdev.stride);
    }

    return HWC3::Error::None;
}

HWC3::Error FbdevFrameComposer::onActiveConfigChange(Display* display) {
    ALOGI("%s: display:%" PRId64, __FUNCTION__, display->getId());
    return HWC3::Error::None;
}

}  // namespace aidl::android::hardware::graphics::composer3::impl
