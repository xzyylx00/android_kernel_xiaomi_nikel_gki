/*
 * nikel lights HAL - small AIDL client used for on-device smoke tests.
 *
 * This talks to android.hardware.light.ILights/default through servicemanager;
 * it does not touch sysfs directly.  Build with build-lights.sh.
 */
#include <android/binder_manager.h>
#include <android/binder_status.h>
#include <aidl/android/hardware/light/ILights.h>
#include <aidl/android/hardware/light/LightType.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

using aidl::android::hardware::light::BrightnessMode;
using aidl::android::hardware::light::FlashMode;
using aidl::android::hardware::light::HwLight;
using aidl::android::hardware::light::HwLightState;
using aidl::android::hardware::light::ILights;
using aidl::android::hardware::light::LightType;

namespace {

constexpr char kServiceName[] = "android.hardware.light.ILights/default";

std::shared_ptr<ILights> Connect() {
    AIBinder* raw = AServiceManager_checkService(kServiceName);
    if (raw == nullptr) {
        fprintf(stderr, "service not registered: %s\n", kServiceName);
        return nullptr;
    }
    ndk::SpAIBinder binder(raw);
    auto lights = ILights::fromBinder(binder);
    if (lights == nullptr) {
        fprintf(stderr, "failed to cast %s to ILights\n", kServiceName);
    }
    return lights;
}

bool FindId(const std::vector<HwLight>& lights, LightType type, int32_t* id) {
    for (const auto& light : lights) {
        if (light.type == type) {
            *id = light.id;
            return true;
        }
    }
    return false;
}

int List(const std::shared_ptr<ILights>& lights) {
    int32_t version = -1;
    auto versionStatus = lights->getInterfaceVersion(&version);
    if (!versionStatus.isOk()) {
        fprintf(stderr, "getInterfaceVersion failed: %s\n",
                versionStatus.getDescription().c_str());
        return 1;
    }

    std::vector<HwLight> available;
    auto status = lights->getLights(&available);
    if (!status.isOk()) {
        fprintf(stderr, "getLights failed: %s\n", status.getDescription().c_str());
        return 1;
    }

    printf("service: %s\n", kServiceName);
    printf("interface version: %d (compiled against %d)\n", version, ILights::version);
    printf("lights: %zu\n", available.size());
    for (const auto& light : available) {
        printf("  id=%d ordinal=%d type=%s\n", light.id, light.ordinal,
               aidl::android::hardware::light::toString(light.type).c_str());
    }
    return 0;
}

bool SetColor(const std::shared_ptr<ILights>& lights, int32_t id, int32_t color) {
    HwLightState state;
    state.color = color;
    state.flashMode = FlashMode::NONE;
    state.flashOnMs = 0;
    state.flashOffMs = 0;
    state.brightnessMode = BrightnessMode::USER;

    auto status = lights->setLightState(id, state);
    if (!status.isOk()) {
        fprintf(stderr, "setLightState(id=%d, color=0x%08x) failed: %s\n", id,
                static_cast<uint32_t>(color), status.getDescription().c_str());
        return false;
    }
    printf("setLightState(id=%d, color=0x%08x) ok\n", id, static_cast<uint32_t>(color));
    return true;
}

bool SetType(const std::shared_ptr<ILights>& lights, LightType type, bool on) {
    std::vector<HwLight> available;
    auto status = lights->getLights(&available);
    if (!status.isOk()) {
        fprintf(stderr, "getLights failed: %s\n", status.getDescription().c_str());
        return false;
    }
    int32_t id = -1;
    if (!FindId(available, type, &id)) {
        fprintf(stderr, "type %s is not advertised by the HAL\n",
                aidl::android::hardware::light::toString(type).c_str());
        return false;
    }
    return SetColor(lights, id, on ? 0xffffffff : 0x00000000);
}

bool ParseOnOff(const char* value, bool* on) {
    if (strcmp(value, "on") == 0 || strcmp(value, "1") == 0) {
        *on = true;
        return true;
    }
    if (strcmp(value, "off") == 0 || strcmp(value, "0") == 0) {
        *on = false;
        return true;
    }
    return false;
}

void Usage(const char* argv0) {
    fprintf(stderr,
            "usage: %s <command>\n"
            "\n"
            "  list                       show the service version and lights\n"
            "  set <id> <argb-hex>        set a light by HAL id (e.g. ffffffff)\n"
            "  backlight <0..255>         LightType.BACKLIGHT (panel DCS 0x51)\n"
            "  buttons on|off             LightType.BUTTONS\n"
            "  keyboard on|off            LightType.KEYBOARD\n"
            "  camera on|off              LightType.CAMERA (LM3643 torch)\n"
            "  flashlight on|off          alias for camera\n"
            "  torch on|off               alias for camera\n"
            "  all off                    turn every advertised light off\n",
            argv0);
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        Usage(argv[0]);
        return 2;
    }
    if (strcmp(argv[1], "help") == 0 || strcmp(argv[1], "--help") == 0 ||
        strcmp(argv[1], "-h") == 0) {
        Usage(argv[0]);
        return 0;
    }

    auto lights = Connect();
    if (lights == nullptr) {
        return 1;
    }

    if (strcmp(argv[1], "list") == 0) {
        return List(lights);
    }

    if (strcmp(argv[1], "set") == 0) {
        if (argc != 4) {
            Usage(argv[0]);
            return 2;
        }
        int32_t id = static_cast<int32_t>(strtol(argv[2], nullptr, 0));
        uint32_t color = static_cast<uint32_t>(strtoul(argv[3], nullptr, 16));
        return SetColor(lights, id, static_cast<int32_t>(color)) ? 0 : 1;
    }

    if (strcmp(argv[1], "backlight") == 0) {
        if (argc != 3) {
            Usage(argv[0]);
            return 2;
        }
        long level = strtol(argv[2], nullptr, 0);
        if (level < 0 || level > 255) {
            fprintf(stderr, "backlight level must be 0..255\n");
            return 2;
        }
        std::vector<HwLight> available;
        auto status = lights->getLights(&available);
        if (!status.isOk()) {
            fprintf(stderr, "getLights failed: %s\n",
                    status.getDescription().c_str());
            return 1;
        }
        int32_t id = -1;
        if (!FindId(available, LightType::BACKLIGHT, &id)) {
            fprintf(stderr, "BACKLIGHT is not advertised by the HAL\n");
            return 1;
        }
        // LightState for BACKLIGHT carries the level in the low byte.
        return SetColor(lights, id, static_cast<int32_t>(level)) ? 0 : 1;
    }

    if (strcmp(argv[1], "all") == 0 && argc == 3 && strcmp(argv[2], "off") == 0) {
        std::vector<HwLight> available;
        auto status = lights->getLights(&available);
        if (!status.isOk()) {
            fprintf(stderr, "getLights failed: %s\n", status.getDescription().c_str());
            return 1;
        }
        bool ok = true;
        for (const auto& light : available) {
            ok = SetColor(lights, light.id, 0) && ok;
        }
        return ok ? 0 : 1;
    }

    if (argc == 3) {
        bool on = false;
        if (!ParseOnOff(argv[2], &on)) {
            Usage(argv[0]);
            return 2;
        }
        if (strcmp(argv[1], "buttons") == 0) {
            return SetType(lights, LightType::BUTTONS, on) ? 0 : 1;
        }
        if (strcmp(argv[1], "keyboard") == 0) {
            return SetType(lights, LightType::KEYBOARD, on) ? 0 : 1;
        }
        if (strcmp(argv[1], "camera") == 0 || strcmp(argv[1], "torch") == 0 ||
            strcmp(argv[1], "flashlight") == 0 || strcmp(argv[1], "flash") == 0) {
            return SetType(lights, LightType::CAMERA, on) ? 0 : 1;
        }
    }

    Usage(argv[0]);
    return 2;
}
