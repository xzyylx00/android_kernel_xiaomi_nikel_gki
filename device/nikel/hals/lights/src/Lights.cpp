/*
 * nikel lights HAL - AIDL android.hardware.light.ILights v2 implementation.
 */
#include "Lights.h"

#include <android/log.h>

#include <cstdint>

#define LOG_TAG "nikel-lights"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

using aidl::android::hardware::light::BrightnessMode;
using aidl::android::hardware::light::FlashMode;
using aidl::android::hardware::light::HwLight;
using aidl::android::hardware::light::HwLightState;
using aidl::android::hardware::light::LightType;

namespace nikel {
namespace lights {
namespace {

constexpr char kPanelBacklightDir[] = "/sys/class/backlight/nikel";
constexpr char kButtonBacklightDir[] = "/sys/class/leds/button-backlight";
constexpr char kFlashlightDir[] = "/sys/class/leds/flashlight";

// AIDL HwLightState.color is ARGB.  LEDs are brightness-only, so use the
// luminance formula from HwLightState.aidl.  A non-zero colour must never
// produce a zero write (that would turn the light off).
int32_t ColorToBrightness(int32_t color) {
    const int32_t rgb = color & 0x00ffffff;
    if (rgb == 0) {
        return 0;
    }
    const int32_t red = (rgb >> 16) & 0xff;
    const int32_t green = (rgb >> 8) & 0xff;
    const int32_t blue = rgb & 0xff;
    int32_t brightness = (77 * red + 150 * green + 29 * blue) >> 8;
    if (brightness == 0) {
        brightness = 1;
    }
    if (brightness > 255) {
        brightness = 255;
    }
    return brightness;
}

}  // namespace

Lights::Lights(bool cameraLed) {
    auto panel = std::make_shared<Led>(kPanelBacklightDir, "panel-backlight");
    if (panel->Exists()) {
        AddLight(0, 0, LightType::BACKLIGHT, panel);
        LOGI("BACKLIGHT(id=0) -> %s/brightness (NT35532 DCS 0x51)",
             kPanelBacklightDir);
    } else {
        LOGE("panel backlight missing at %s/brightness", kPanelBacklightDir);
    }

    auto button = std::make_shared<Led>(kButtonBacklightDir, "button-backlight");
    if (button->Exists()) {
        AddLight(1, 0, LightType::BUTTONS, button);
        AddLight(2, 0, LightType::KEYBOARD, button);
        LOGI("BUTTONS(id=1)/KEYBOARD(id=2) -> %s/brightness", kButtonBacklightDir);
    } else {
        LOGE("button backlight missing at %s/brightness", kButtonBacklightDir);
    }

    if (cameraLed) {
        auto flash = std::make_shared<Led>(kFlashlightDir, "flashlight");
        if (flash->Exists()) {
            AddLight(3, 0, LightType::CAMERA, flash);
            LOGI("CAMERA(id=3) -> %s/brightness (LM3643)", kFlashlightDir);
            LOGI("note: CAMERA is the privacy-indicator type; the stock QS torch "
                 "tile uses CameraManager, not this HAL");
        } else {
            LOGE("flashlight missing at %s/brightness", kFlashlightDir);
        }
    } else {
        LOGI("camera/torch light disabled (--without-camera)");
    }

    if (entries_.empty()) {
        LOGE("no usable LED class devices found");
    }
}

void Lights::AddLight(int32_t id, int32_t ordinal, LightType type,
                      const std::shared_ptr<Led>& led) {
    Entry entry;
    entry.hw.id = id;
    entry.hw.ordinal = ordinal;
    entry.hw.type = type;
    entry.led = led;
    entries_.push_back(std::move(entry));
}

ndk::ScopedAStatus Lights::getLights(std::vector<HwLight>* out) {
    std::lock_guard<std::mutex> lock(mutex_);
    out->clear();
    out->reserve(entries_.size());
    for (const auto& entry : entries_) {
        out->push_back(entry.hw);
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus Lights::setLightState(int32_t id, const HwLightState& state) {
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.begin();
    for (; it != entries_.end(); ++it) {
        if (it->hw.id == id) {
            break;
        }
    }
    if (it == entries_.end()) {
        LOGE("setLightState: unsupported id=%d", id);
        return ndk::ScopedAStatus::fromExceptionCode(EX_UNSUPPORTED_OPERATION);
    }

    if (state.flashMode != FlashMode::NONE) {
        // There is no notification LED on nikel, and the key backlight is a
        // simple on/off GPIO.  Treat a flash request as a steady state; this
        // matches the AIDL "best effort" contract.
        LOGI("id=%d: flashMode=%d ignored (steady state)", id,
             static_cast<int>(state.flashMode));
    }
    if (state.brightnessMode == BrightnessMode::SENSOR) {
        LOGD("id=%d: brightnessMode=SENSOR treated as USER", id);
    }

    // Legacy light_state_t uses the low byte of color as the display
    // brightness for LIGHT_ID_BACKLIGHT.  Do not run the luminance formula
    // here: for a value such as 0x00000080 the formula would return ~75
    // instead of 128.
    int32_t brightness;
    if (it->hw.type == LightType::BACKLIGHT) {
        brightness = state.color & 0xff;
    } else {
        brightness = ColorToBrightness(state.color);
    }
    if (!it->led->SetBrightness(brightness)) {
        LOGE("id=%d (%s): failed to set brightness %d", id, it->led->name().c_str(),
             brightness);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    it->lastState = state;
    LOGD("id=%d type=%s color=0x%08x -> %s=%d", id,
         aidl::android::hardware::light::toString(it->hw.type).c_str(),
         static_cast<uint32_t>(state.color), it->led->name().c_str(), brightness);
    return ndk::ScopedAStatus::ok();
}

}  // namespace lights
}  // namespace nikel
