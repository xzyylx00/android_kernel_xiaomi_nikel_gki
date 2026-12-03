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

#include "ComposerResources.h"

#include <aidlcommonsupport/NativeHandle.h>

#include <limits>

namespace aidl::android::hardware::graphics::composer3::impl {

ComposerResources::~ComposerResources() { clear(); }

HWC3::Error ComposerResources::init() { return HWC3::Error::None; }

std::unique_ptr<ComposerResourceReleaser> ComposerResources::createReleaser(bool isBuffer) {
    return std::make_unique<ComposerResourceReleaser>(isBuffer);
}

void ComposerResources::release(native_handle_t* handle) {
    if (handle == nullptr) return;
    native_handle_close(handle);
    native_handle_delete(handle);
}

void ComposerResources::clear() {
    for (auto& [_, handle] : mSlots) release(handle);
    mSlots.clear();
    mDisplays.clear();
    mMustValidate.clear();
}

bool ComposerResources::hasDisplay(int64_t displayId) {
    return mDisplays.count(displayId) != 0;
}

HWC3::Error ComposerResources::addPhysicalDisplay(int64_t displayId) {
    DEBUG_LOG("%s: display:%" PRId64, __FUNCTION__, displayId);
    mDisplays.insert(displayId);
    mMustValidate[displayId] = false;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::addVirtualDisplay(int64_t displayId,
                                                 uint32_t /*outputBufferCacheSize*/) {
    mDisplays.insert(displayId);
    mMustValidate[displayId] = false;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::removeDisplay(int64_t displayId) {
    erasePrefix(displayId, std::numeric_limits<int64_t>::min());
    mDisplays.erase(displayId);
    mMustValidate.erase(displayId);
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::setDisplayClientTargetCacheSize(int64_t /*displayId*/,
                                                               uint32_t /*cacheSize*/) {
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::getDisplayClientTargetCacheSize(int64_t /*displayId*/,
                                                               size_t* outCacheSize) {
    if (outCacheSize != nullptr) *outCacheSize = 0;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::getDisplayOutputBufferCacheSize(int64_t /*displayId*/,
                                                               size_t* outCacheSize) {
    if (outCacheSize != nullptr) *outCacheSize = 0;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::addLayer(int64_t displayId, int64_t layerId,
                                        uint32_t /*bufferCacheSize*/) {
    DEBUG_LOG("%s: display:%" PRId64 " layer:%" PRId64, __FUNCTION__, displayId, layerId);
    mDisplays.insert(displayId);
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::removeLayer(int64_t displayId, int64_t layerId) {
    erasePrefix(displayId, layerId);
    return HWC3::Error::None;
}

void ComposerResources::setDisplayMustValidateState(int64_t displayId, bool mustValidate) {
    mMustValidate[displayId] = mustValidate;
}

bool ComposerResources::mustValidateDisplay(int64_t displayId) {
    auto it = mMustValidate.find(displayId);
    return it != mMustValidate.end() && it->second;
}

void ComposerResources::erasePrefix(int64_t displayId, int64_t layerId) {
    for (auto it = mSlots.begin(); it != mSlots.end();) {
        if (std::get<0>(it->first) == displayId &&
            (layerId == std::numeric_limits<int64_t>::min() || std::get<1>(it->first) == layerId)) {
            release(it->second);
            it = mSlots.erase(it);
        } else {
            ++it;
        }
    }
}

HWC3::Error ComposerResources::importHandle(
    const aidl::android::hardware::common::NativeHandle& handle, buffer_handle_t* outHandle) {
    if (outHandle == nullptr) return HWC3::Error::BadParameter;
    native_handle_t* imported = ::android::dupFromAidl(handle);
    if (imported == nullptr) {
        ALOGE("%s: failed to import native handle", __FUNCTION__);
        return HWC3::Error::NoResources;
    }
    *outHandle = imported;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::updateSlot(
    const SlotKey& key, const aidl::android::hardware::common::NativeHandle& handle,
    buffer_handle_t* outHandle) {
    native_handle_t* imported = ::android::dupFromAidl(handle);
    if (imported == nullptr) {
        ALOGE("%s: failed to import buffer for slot %u", __FUNCTION__, std::get<2>(key));
        return HWC3::Error::NoResources;
    }

    auto it = mSlots.find(key);
    if (it != mSlots.end()) {
        release(it->second);
        it->second = imported;
    } else {
        mSlots.emplace(key, imported);
    }

    *outHandle = imported;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::lookupSlot(const SlotKey& key, buffer_handle_t* outHandle) {
    auto it = mSlots.find(key);
    if (it == mSlots.end()) {
        ALOGE("%s: no cached buffer for display:%" PRId64 " layer:%" PRId64 " slot:%u",
              __FUNCTION__, std::get<0>(key), std::get<1>(key), std::get<2>(key));
        return HWC3::Error::BadParameter;
    }
    *outHandle = it->second;
    return HWC3::Error::None;
}

HWC3::Error ComposerResources::getSlot(int64_t displayId, int64_t layerId, const Buffer& buffer,
                                       buffer_handle_t* outHandle) {
    if (outHandle == nullptr) return HWC3::Error::BadParameter;
    const SlotKey key(displayId, layerId, static_cast<uint32_t>(buffer.slot));
    if (buffer.handle.has_value()) {
        return updateSlot(key, *buffer.handle, outHandle);
    }
    return lookupSlot(key, outHandle);
}

HWC3::Error ComposerResources::getDisplayReadbackBuffer(
    int64_t displayId, const aidl::android::hardware::common::NativeHandle& handle,
    buffer_handle_t* outHandle, ComposerResourceReleaser* /*releaser*/) {
    const SlotKey key(displayId, -1, 0);
    if (::android::isAidlNativeHandleEmpty(handle)) {
        return lookupSlot(key, outHandle);
    }
    return updateSlot(key, handle, outHandle);
}

HWC3::Error ComposerResources::getDisplayClientTarget(int64_t displayId, const Buffer& buffer,
                                                      buffer_handle_t* outHandle,
                                                      ComposerResourceReleaser* /*releaser*/) {
    return getSlot(displayId, -1, buffer, outHandle);
}

HWC3::Error ComposerResources::getDisplayOutputBuffer(int64_t displayId, const Buffer& buffer,
                                                      buffer_handle_t* outHandle,
                                                      ComposerResourceReleaser* /*releaser*/) {
    return getSlot(displayId, -2, buffer, outHandle);
}

HWC3::Error ComposerResources::getLayerBuffer(int64_t displayId, int64_t layerId,
                                              const Buffer& buffer, buffer_handle_t* outHandle,
                                              ComposerResourceReleaser* /*releaser*/) {
    return getSlot(displayId, layerId, buffer, outHandle);
}

HWC3::Error ComposerResources::getLayerSidebandStream(
    int64_t displayId, int64_t layerId,
    const aidl::android::hardware::common::NativeHandle& handle, buffer_handle_t* outHandle,
    ComposerResourceReleaser* /*releaser*/) {
    const SlotKey key(displayId, layerId, 0xFFFFFFFFu);
    if (::android::isAidlNativeHandleEmpty(handle)) {
        return lookupSlot(key, outHandle);
    }
    return updateSlot(key, handle, outHandle);
}

}  // namespace aidl::android::hardware::graphics::composer3::impl
