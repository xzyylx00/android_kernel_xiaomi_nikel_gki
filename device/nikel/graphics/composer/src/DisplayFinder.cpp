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

#include "DisplayFinder.h"

#include "Fbdev.h"
#include "Time.h"

namespace aidl::android::hardware::graphics::composer3::impl {

namespace {
constexpr uint32_t kPanelWidth = 1080;
constexpr uint32_t kPanelHeight = 1920;
constexpr uint32_t kPanelDpiX = 420;
constexpr uint32_t kPanelDpiY = 420;
constexpr uint32_t kRefreshRateHz = 60;
}  // namespace

HWC3::Error findDisplays(std::vector<DisplayMultiConfigs>* outDisplays) {
    outDisplays->clear();

    uint32_t width = kPanelWidth;
    uint32_t height = kPanelHeight;
    uint32_t dpiX = kPanelDpiX;
    uint32_t dpiY = kPanelDpiY;

    FbdevInfo fb = {};
    if (FbdevOpen(&fb, /*map=*/false) == HWC3::Error::None) {
        if (fb.width > 0 && fb.height > 0) {
            width = fb.width;
            height = fb.height;
            dpiX = fb.dpiX;
            dpiY = fb.dpiY;
        }
        FbdevClose(&fb);
    } else {
        ALOGW("%s: using %ux%u fallback display", __FUNCTION__, width, height);
    }

    DisplayMultiConfigs display;
    display.displayId = 0;
    display.activeConfigId = 0;
    display.configs.push_back(DisplayConfig(0, static_cast<int32_t>(width),
                                            static_cast<int32_t>(height),
                                            static_cast<int32_t>(dpiX),
                                            static_cast<int32_t>(dpiY),
                                            HertzToPeriodNanos(kRefreshRateHz)));

    outDisplays->push_back(std::move(display));

    DisplayConfig::addConfigGroups(&outDisplays->back().configs);
    return HWC3::Error::None;
}

}  // namespace aidl::android::hardware::graphics::composer3::impl
