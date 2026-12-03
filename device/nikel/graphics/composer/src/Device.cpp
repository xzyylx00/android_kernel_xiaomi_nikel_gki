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

#include "Device.h"

#include "FbdevFrameComposer.h"
#include "FrameComposer.h"

namespace aidl::android::hardware::graphics::composer3::impl {

Device& Device::getInstance() {
    static Device instance;
    return instance;
}

HWC3::Error Device::getComposer(FrameComposer** outComposer) {
    std::unique_lock<std::mutex> lock(mMutex);

    if (mComposer == nullptr) {
        mComposer = std::make_unique<FbdevFrameComposer>();
        if (!mComposer) {
            ALOGE("%s failed to allocate FrameComposer", __FUNCTION__);
            return HWC3::Error::NoResources;
        }

        HWC3::Error error = mComposer->init();
        if (error != HWC3::Error::None) {
            ALOGE("%s failed to init FrameComposer", __FUNCTION__);
            mComposer.reset();
            return error;
        }
    }

    *outComposer = mComposer.get();
    return HWC3::Error::None;
}

}  // namespace aidl::android::hardware::graphics::composer3::impl
