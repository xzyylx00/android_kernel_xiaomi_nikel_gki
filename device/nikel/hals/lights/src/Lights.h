/*
 * nikel lights HAL - AIDL android.hardware.light.ILights v2 implementation.
 *
 * LightType (AIDL v2) has no FLASHLIGHT/CAMERA_FLASH value.  The usable
 * mapping on nikel is:
 *
 *   BACKLIGHT (0) -> /sys/class/backlight/nikel/brightness (NT35532 DCS 0x51)
 *   BUTTONS   (2) -> /sys/class/leds/button-backlight/brightness
 *   KEYBOARD  (1) -> same capacitive-key backlight
 *   CAMERA    (9) -> /sys/class/leds/flashlight/brightness (LM3643 torch)
 *
 * BACKLIGHT is the legacy display-brightness light.  Android 15's Settings
 * brightness slider normally goes through composer3
 * IComposerClient.setDisplayBrightness() instead; the composer HAL writes the
 * same /sys/class/backlight/nikel node.  Both paths are provided so the HAL is
 * complete and the framework path works.
 *
 * CAMERA is the "camera privacy indicator" type in the framework.  Exposing it
 * lets a privileged app / custom tile drive the torch through LightsManager,
 * but the stock Android 15 QS flashlight tile uses CameraManager and therefore
 * still needs android.hardware.camera.provider.  See TORCH-TILE.md.
 */
#pragma once

#include <aidl/android/hardware/light/BnLights.h>
#include <aidl/android/hardware/light/HwLight.h>
#include <aidl/android/hardware/light/HwLightState.h>

#include <memory>
#include <mutex>
#include <vector>

#include "Led.h"

namespace nikel {
namespace lights {

class Lights : public aidl::android::hardware::light::BnLights {
  public:
    // cameraLed=false is a diagnostic mode that hides the CAMERA light; the
    // normal build exposes it.
    explicit Lights(bool cameraLed = true);

    ndk::ScopedAStatus setLightState(
        int32_t id,
        const aidl::android::hardware::light::HwLightState& state) override;

    ndk::ScopedAStatus getLights(
        std::vector<aidl::android::hardware::light::HwLight>* out) override;

  private:
    struct Entry {
        aidl::android::hardware::light::HwLight hw;
        std::shared_ptr<Led> led;
        aidl::android::hardware::light::HwLightState lastState{};
    };

    void AddLight(int32_t id, int32_t ordinal,
                  aidl::android::hardware::light::LightType type,
                  const std::shared_ptr<Led>& led);

    std::mutex mutex_;
    std::vector<Entry> entries_;
};

}  // namespace lights
}  // namespace nikel
