# nikel lights HAL — AIDL `android.hardware.light.ILights` v2

Status: **host-side build complete**; on-device deploy/test pending (phone was
off/charging, no adb commands were run after the drop).

## Interface

- Service: `android.hardware.light.ILights/default`
- AIDL package: `android.hardware.light`
- Version: **2** (`getInterfaceVersion()` returns 2), built against the frozen
  API snapshot `AOSP/hardware/interfaces/light/aidl/aidl_api/android.hardware.light/2`
- Methods: `getLights()` and `setLightState(id, state)`
- `getLightState()` does **not** exist in v1 or v2 of `ILights`; only the
  app-facing `LightsManager` has a `getLightState` API. The HAL therefore
  cannot report state back to the framework.

`LightType` in v2 is:

```
BACKLIGHT=0 KEYBOARD=1 BUTTONS=2 BATTERY=3 NOTIFICATIONS=4
ATTENTION=5 BLUETOOTH=6 WIFI=7 MICROPHONE=8 CAMERA=9
```

There is **no FLASHLIGHT or CAMERA_FLASH value**. The torch is represented by
`CAMERA=9` for the purposes of this HAL (see `TORCH-TILE.md` for the stock QS
tile, which does not use Lights HAL at all).

## Mapping

| HAL id | LightType | sysfs attribute | notes |
|---|---|---|---|
| 0 | `BACKLIGHT` | `/sys/class/backlight/nikel/brightness` | NT35532 panel, DCS `0x51`, max 255 |
| 1 | `BUTTONS` | `/sys/class/leds/button-backlight/brightness` | capacitive key backlight, max 255 |
| 2 | `KEYBOARD` | same as `BUTTONS` | same physical LED |
| 3 | `CAMERA` | `/sys/class/leds/flashlight/brightness` | LM3643, both dies, max 255 |

`BACKLIGHT` uses the low byte of `HwLightState.color` as the level (the
legacy `light_state_t` convention), not the RGB luminance formula.  The
kernel side is `nikel_backlight.ko` in `device/nikel/kmod/`: it writes the
DCS `0x51` short packet through DSI0's video-mode VM-command window and
drives the backlight-enable pad GPIO50.

Android 15's Settings brightness slider normally calls
`IComposerClient.setDisplayBrightness()` rather than the Lights HAL.  The
nikel composer3 service writes the same sysfs node from
`Display::setBrightness()` (0.0..1.0 -> 0..255, negative -> 0), so both paths
control the panel.

`HwLightState.color` is ARGB; the HAL uses the luminance formula from the AIDL
comment:

```
brightness = (77*R + 150*G + 29*B) >> 8
```

with a floor of 1 for any non-zero colour and a clamp to `max_brightness`.
`flashMode` is treated as a steady state (there is no notification LED and the
key backlight is a simple GPIO); `brightnessMode` is accepted but ignored.
Unknown ids return `EX_UNSUPPORTED_OPERATION`.

The CAMERA mapping means a privileged app using `LightsManager` (or a custom
QS tile) can drive the torch. **`CAMERA` is also the framework's camera-privacy
indicator type**; if the ROM enables the camera privacy light, system_server
can drive this light when a camera is active. Start the service with
`--without-camera` to omit it.

## Build

Host-side only, NDK r27c + CMake + Ninja:

```sh
cd device/nikel/hals/lights
./build-lights.sh
```

Defaults can be overridden with `AOSP`, `ANDROID_NDK_HOME`, `NIKEL_LIGHTS_BUILD`
and `JOBS`. The script uses:

- `AOSP/prebuilts/build-tools/linux-x86/bin/aidl`
- `AOSP/hardware/interfaces/light/aidl/aidl_api/android.hardware.light/2`
- `AOSP/prebuilts/vndk/v34/arm64/.../llndk-stub/libbinder_ndk.so`
- `build-gpu/android-ndk-r27c` (API 35, arm64-v8a, c++_static)

Output (`build-gpu/lights/bundle` by default):

```
vendor/bin/hw/android.hardware.light-service.nikel
vendor/etc/init/android.hardware.light-service.nikel.rc
vendor/etc/vintf/manifest/android.hardware.light-service.nikel.xml
test/android.hardware.light-service.nikel-runtime
test/nikel-light-test
test/nikel-light-test-runtime
test/deploy-lights-device.sh
test/test-lights-device.sh
```

The `-runtime` binary is the same implementation compiled with local
(non-VINTF) stability. It exists only because servicemanager caches the device
VINTF manifest at boot and rejects a vintf-stable service that was not declared
when it started. Use it for a smoke test on an already-booted device.

## Deploy / test

Production (next boot; init rc + VINTF fragment are required):

```sh
# persistent path for the nikel boot ramdisk / gpu016 image
cp -a handoff/gpu/2026-12-03/lights/vendor/. device/nikel/vendor-ramdisk/
# ... then rebuild/pack the boot image as usual

# or, on a writable /vendor for a one-off test:
cp -a build-gpu/lights/bundle/vendor/. /vendor/
```

`/vendor` on the current GSI boot is part of the boot ramdisk, so a runtime
`adb push` into `/vendor` is **not** persistent across a reboot. The handoff
`vendor/` tree (or `device/nikel/vendor-ramdisk/`) is the staging path that
gpu016 must actually include.

The fragment must be present under `/vendor/etc/vintf/manifest/` **before**
servicemanager starts. A vintf-stable AIDL service added on a running system
fails `AServiceManager_addService()` with:

```
VINTF declaration error.
```

Runtime smoke test on a booted, rooted device (does not restart the framework):

```sh
./deploy-lights-device.sh --runtime
```

It stages the production files in `/vendor`, pushes the `-runtime` service and
test client, starts the service with `nohup`, runs `test-lights-device.sh`,
reads the sysfs values, and leaves the process running for inspection. Stop it
with:

```sh
adb shell pkill -f '^/vendor/bin/hw/android.hardware.light-service.nikel-runtime'
```

`--vintf` stages only the production files and prints the boot requirement;
`--without-camera` omits the CAMERA light; `--no-test` skips the smoke test.

Direct client commands:

```sh
nikel-light-test list
nikel-light-test backlight 0..255
nikel-light-test buttons on|off
nikel-light-test keyboard on|off
nikel-light-test camera on|off
nikel-light-test flashlight on|off
nikel-light-test torch on|off
nikel-light-test set <id> <argb-hex>
nikel-light-test all off
```

Framework checks after a boot that includes the fragment:

```sh
service check android.hardware.light.ILights/default   # found
dumpsys lights                                         # should list 4 lights (BACKLIGHT first)
cmd lights                                             # "No shell command implementation."
```

`cmd lights` has no implementation in Android 15's lights service; that is
expected and unrelated to the HAL. `dumpsys lights` reflects the service that
system_server bound at boot; before a reboot it may still show the old
"Service: hidl" fallback.

## SELinux

The device is currently `Permissive`. The platform `service_contexts` already
has:

```
android.hardware.light.ILights/default  u:object_r:hal_light_service:s0
```

and `hal_light.te` grants `sysfs_leds` access. For an enforcing build the init
service will need the usual HAL domain transition (`hal_light_server`, e.g. a
`seclabel`/vendor policy rule); that is outside this HAL's source but is the
only expected policy follow-up.

## Files

```
CMakeLists.txt
build-lights.sh
src/Led.{h,cpp}        sysfs brightness helper
src/Lights.{h,cpp}     ILights v2 implementation
src/Main.cpp           service registration
test/LightTest.cpp     AIDL client used by the smoke test
rc/                    init rc
vintf/                 VINTF fragment
deploy-lights-device.sh
test-lights-device.sh
TORCH-TILE.md
```
