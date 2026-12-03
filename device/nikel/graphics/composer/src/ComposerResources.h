/*
 * Copyright (C) 2022 The Android Open Source Project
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

// Local replacement for the HIDL composer-resources/2.2 helper.
//
// The goldfish composer imported every buffer through the gralloc mapper and
// kept a slot cache.  This device has no gralloc service yet, so the composer
// owns the native handles itself: the dma-buf fds are dup()ed (the AIDL
// ParcelFileDescriptor that delivered them is closed as soon as
// executeCommands() returns) and cached per display/layer/slot.

#ifndef ANDROID_HWC_COMPOSERRESOURCES_H
#define ANDROID_HWC_COMPOSERRESOURCES_H

#include <map>
#include <memory>
#include <set>
#include <tuple>

#include <cutils/native_handle.h>

#include "Common.h"

namespace aidl::android::hardware::graphics::composer3::impl {

class ComposerResourceReleaser {
   public:
    explicit ComposerResourceReleaser(bool /*isBuffer*/) {}
    virtual ~ComposerResourceReleaser() = default;
};

class ComposerResources {
   public:
    ComposerResources() = default;
    ~ComposerResources();

    HWC3::Error init();

    std::unique_ptr<ComposerResourceReleaser> createReleaser(bool isBuffer);

    void clear();
    bool hasDisplay(int64_t display);

    HWC3::Error addPhysicalDisplay(int64_t display);
    HWC3::Error addVirtualDisplay(int64_t displayId, uint32_t outputBufferCacheSize);
    HWC3::Error removeDisplay(int64_t display);

    HWC3::Error setDisplayClientTargetCacheSize(int64_t displayId, uint32_t clientTargetCacheSize);
    HWC3::Error getDisplayClientTargetCacheSize(int64_t displayId, size_t* outCacheSize);
    HWC3::Error getDisplayOutputBufferCacheSize(int64_t displayId, size_t* outCacheSize);

    HWC3::Error addLayer(int64_t displayId, int64_t layerId, uint32_t bufferCacheSize);
    HWC3::Error removeLayer(int64_t displayId, int64_t layer);

    void setDisplayMustValidateState(int64_t displayId, bool mustValidate);
    bool mustValidateDisplay(int64_t displayId);

    HWC3::Error getDisplayReadbackBuffer(
        int64_t displayId, const aidl::android::hardware::common::NativeHandle& handle,
        buffer_handle_t* outHandle, ComposerResourceReleaser* bufReleaser);

    HWC3::Error getDisplayClientTarget(int64_t displayId, const Buffer& buffer,
                                       buffer_handle_t* outHandle,
                                       ComposerResourceReleaser* bufReleaser);

    HWC3::Error getDisplayOutputBuffer(int64_t displayId, const Buffer& buffer,
                                       buffer_handle_t* outHandle,
                                       ComposerResourceReleaser* bufReleaser);

    HWC3::Error getLayerBuffer(int64_t displayId, int64_t layerId, const Buffer& buffer,
                               buffer_handle_t* outBufferHandle,
                               ComposerResourceReleaser* bufReleaser);

    HWC3::Error getLayerSidebandStream(
        int64_t displayId, int64_t layerId,
        const aidl::android::hardware::common::NativeHandle& rawHandle,
        buffer_handle_t* outStreamHandle, ComposerResourceReleaser* bufReleaser);

   private:
    using SlotKey = std::tuple<int64_t /*display*/, int64_t /*layer*/, uint32_t /*slot*/>;

    HWC3::Error importHandle(const aidl::android::hardware::common::NativeHandle& handle,
                             buffer_handle_t* outHandle);
    HWC3::Error updateSlot(const SlotKey& key,
                           const aidl::android::hardware::common::NativeHandle& handle,
                           buffer_handle_t* outHandle);
    HWC3::Error lookupSlot(const SlotKey& key, buffer_handle_t* outHandle);
    HWC3::Error getSlot(int64_t displayId, int64_t layerId, const Buffer& buffer,
                        buffer_handle_t* outHandle);

    void erasePrefix(int64_t displayId, int64_t layerId);
    static void release(native_handle_t* handle);

    std::map<SlotKey, native_handle_t*> mSlots;
    std::set<int64_t> mDisplays;
    std::map<int64_t, bool> mMustValidate;
};

}  // namespace aidl::android::hardware::graphics::composer3::impl

#endif
