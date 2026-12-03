/*
 * nikel lights HAL - sysfs LED helper.
 *
 * The nikel kernel exposes two LED class devices:
 *   /sys/class/leds/button-backlight/brightness   (0..255, on/off semantics)
 *   /sys/class/leds/flashlight/brightness         (LM3643, both dies, 0..255)
 *
 * Both are chmod 0666 by the in-tree drivers / vendor ueventd.rc, so the HAL
 * can run as the "system" user instead of root.
 */
#pragma once

#include <string>

namespace nikel {
namespace lights {

class Led {
  public:
    Led(std::string directory, std::string name);

    // True when the brightness attribute exists.  Used to decide whether a
    // logical light should be advertised by getLights().
    bool Exists() const;

    // Write 0..max_brightness.  Returns false on any sysfs error.
    bool SetBrightness(int level);

    // max_brightness, or 255 if the attribute is missing/unreadable.
    int MaxBrightness();

    const std::string& name() const { return name_; }
    const std::string& directory() const { return directory_; }

  private:
    std::string directory_;
    std::string name_;
    std::string brightnessPath_;
    std::string maxPath_;
    int maxBrightness_ = -1;
};

}  // namespace lights
}  // namespace nikel
