# nikel-gki — GKI 6.6 + stock LineageOS 22.2 GSI on the Redmi Note 4 (MT6797)

Bring-up of the Xiaomi Redmi Note 4 (`nikel`, MediaTek MT6797 / Helio X20)
with a **GKI 6.6 kernel** and an unmodified stock **LineageOS 22.2 arm64
GSI** (Android 15), without a vendor partition.

Board support lives in the device tree and in loadable modules stored in the
boot ramdisk; the GSI partition is never written. This repository contains
the sources, the kernel deltas, the ramdisk contents and the documentation
of the hardware findings. **No build artifacts or binaries are committed**
(see “Binary inputs” below).

## Compatibility

| Attribute | Value |
|---|---|
| Device | Xiaomi Redmi Note 4 (`nikel`), MediaTek MT6797 / Helio X20 |
| Kernel | Android GKI **6.6.144**, branch `android15-6.6`, base commit `aa8f225d`, clang r510928 |
| KMI | unmodified — no KMI/ABI changes; board support is DT + loadable modules |
| GSI | **Android 15 arm64 GSI (API 35)**, framework matrix 202404 |
| Tested GSI | LineageOS 22.2, build `lineage-22.2-20250621-UNOFFICIAL-gsi_arm64_vN`, sha256 `e62cd06f66e4643ecc69848ddfa31c6d259a2aaba2cb49ae113e0d6f03ec0d0c` |
| GSI mount | read-only at `/dev/mmcblk0p27` (`/system_raw`), byte-identical |
| VINTF | device manifest 8.0, target-level 7 |
| Boot | `/dev/block/mmcblk0p21`, 16 MiB, MTK v0 header, page 2048, `bootopt=64S3,32N2,64N2` |

The same data is machine-readable in `compatibility.json`.  Other Android 15
arm64 GSIs that implement the same framework matrix should work, provided
they are flashed unmodified and mounted read-only.

## Status

| Area | State |
|---|---|
| Boot chain (old MTK v0 header, p21, first-stage init) | working |
| GSI mounted read-only, `/vendor` from the boot ramdisk | working |
| `adb shell` on the stock GSI | working |
| Display: kernel console on the panel (LK DSI + RDMA0 re-init) | working |
| Touch: FT5346, multi-touch input device | working |
| Sensors: BMI160 accel/gyro, YAS537 magnetometer, LTR579 ALS/PS | kernel drivers working; AIDL sensors HAL built and registered (`docs/SENSORS-HAL-IMPLEMENTATION-2026-12-03.md`) |
| Fuel gauge: CW2015 (`/sys/class/power_supply/battery`) | working |
| Charger: BQ24296 (status/online/limits, watchdog handling) | working |
| KeyMint + gatekeeper + keystore2 | working (`keystore_cli_v2 generate/list/delete`) |
| Health / power / power.stats / dumpstate HALs | working |
| HAL services (camera-torch, lights, sensors, vibrator, composer3, allocator) | registered at boot; torch-only camera provider, no streaming |
| Backlight | `nikel_backlight.ko` + lights `BACKLIGHT` + composer3 brightness; DSI `0x51` path packaged, hardware test pending |
| HPS (A72 hotplug) | daemon runs (`init.svc.nikel_hps=running`) with safe `dry_run=1`; fixed static ET_EXEC build |
| CPU down-clocks | proven on device: 897→806 MHz and 1274→1092 MHz, exact restore; module is runtime-only |
| CPU up-clock / DA9214 | blocked: BUCKA reads return `0x00` under mainline i2c; no blind up-clock |
| USB adb across `adb root` | `-71` root-caused and removed in gpu021; post-flash confirmation pending |
| Buttons (power, volume up/down) | working (`nikel-pwrkey`, `nikel-keypad`) |
| Button backlight (GPIO252) | working (`/sys/class/leds/button-backlight`) |
| Flashlight (LM3643 dual-tone) | working (`/sys/class/leds/flashlight`, `cold`/`warm`) |
| Vibrator (MT6351) | working (`/sys/class/timed_output/vibrator/enable`) |
| Full apexd/vold/netd/zygote | working; netd stable with BPF, netfilter and XFRM/xt_policy |
| system_server | working; `sys.boot_completed=1`, no OOM/watchdog loop |
| GPU: Mali-T880 via mainline Panfrost | working; Mesa 24.3.4 vendor EGL, composer3 + allocator, mapper on cust |
| SurfaceFlinger / boot animation | working at 1080x1920; launcher/UI rendered |
| Android UI / launcher | working — Trebuchet + app widgets + touch; see `docs/APPWIDGET-FEATURE-2026-12-03.md` |
| App widgets | working (`android.software.app_widgets`, `AppWidgetService`, launcher host) |
| Audio | working via goldfish/ranchu HIDL 7.1 software HAL; speaker/NullSink preview |
| Touch | working (FT5x06 `nikel-touch`, IDC at `/vendor/usr/idc`) |
| Bluetooth framework feature | present: `android.hardware.bluetooth` true, `bluetooth_manager` registers, `cmd bluetooth_manager enable` succeeds |
| Bluetooth HCI | **blocked**: STP link fails the framework burst with `-EPROTO` (`-71`); manual 3-command HCI passes, `/dev/stpbt` is not recoverable without reboot (`docs/BLUETOOTH-2026-12-03.md`) |
| Real camera | **not feasible now**: torch-only AIDL provider; 3.18 sensor/ISP drivers only, no MTK camera HAL, missing ION/M4U/CMDQ/VCAM (`docs/CAMERA-WIFI-FEASIBILITY-2026-12-03.md`) |
| Wi-Fi | **blocked**: vendor gen3 WLAN needs a 6.6 port and conflicts with the mainline CONSYS owner used for BT (same doc) |
| eMMC boot watchdog | latent: first-stage MMC waits can exceed the armed 31 s watchdog; not changed in gpu021 (`docs/EMMC-BOOT-2026-12-03.md`) |

SELinux runs permissive because the GSI ships no vendor policy; the vendor
HALs therefore run in the `init` domain.

## Subsystem plans (proposed, awaiting review)

| Area | Document |
|---|---|
| **Canonical current status (2026-12-03)** | **`docs/STATUS-2026-12-03.md`** |
| USB adb `-71` fix | `docs/USB-ADB-2026-12-03.md` |
| CPU speed / cpufreq | `docs/CPU-SPEED-2026-12-03.md` |
| Bluetooth | `docs/BLUETOOTH-2026-12-03.md` |
| eMMC / boot watchdog | `docs/EMMC-BOOT-2026-12-03.md` |
| Buttons / torch | `docs/BUTTONS-TORCH-2026-12-03.md` |
| Camera torch | `docs/CAMERA-TORCH-2026-12-03.md` |
| Camera / Wi-Fi feasibility | `docs/CAMERA-WIFI-FEASIBILITY-2026-12-03.md` |
| Sensors HAL | `docs/SENSORS-HAL-IMPLEMENTATION-2026-12-03.md` |
| Modem, Wi-Fi, Bluetooth | `docs/CONNECTIVITY-PLAN.md` |
| Video and audio encode/decode/playback | `docs/MEDIA-PLAN.md` |
| Audio HAL (goldfish/ranchu) | `docs/AUDIO-HAL-PLAN-2026-12-02.md` |
| Touch IDC | `docs/TOUCH-2026-12-02.md` |
| App widgets / launcher | `docs/APPWIDGET-FEATURE-2026-12-03.md` |
| GPU / Android UI | `docs/GPU-PLAN.md` |

## Design constraints

- **GSI is read-only and byte-identical.** `/dev/mmcblk0p27` is mounted at
  `/system_raw` read-only; the boot root is an overlayfs with a tmpfs upper
  layer, so first-stage edits never touch p27.
- **GKI-compatible.** No KMI/ABI file is modified. Board code is device
  tree, and drivers are loadable modules in the boot ramdisk (`/vendor`).
- **No vendor partition.** All vendor drivers, firmware and HALs live in the
  boot ramdisk as `/vendor` (rootfs).
- **Old MTK boot format** (page 2048, header v0) for LK; boot partition p21
  is 16 MiB.

## Layout

| Path | Contents |
|---|---|
| `compatibility.json` | machine-readable kernel / GSI / boot compatibility |
| `build.sh` | builds the kernel, the modules and the boot image |
| `device/nikel/` | DTS, defconfig, first-stage `init-probe.c`, boot packer |
| `device/nikel/kmod/` | loadable modules (touch, charger, sensors, keys, LEDs, backlight, cpufreq, vibrator, …) |
| `device/nikel/hals/` | AIDL HAL sources: camera-torch, lights, sensors, vibrator |
| `device/nikel/services/hps/` | A72 hotplug (HPS) userspace daemon |
| `device/nikel/vendor-ramdisk/` | `/vendor` sources (init rc, VINTF, props, helper scripts) |
| `patches/` | kernel deltas as plain files + the file list |
| `docs/` | notes |
| `scripts/` | build-input preparation, flashing and log capture helpers |
| `tools/` | host-side log readers |

## Binary inputs (intentionally not committed)

The tree is source-only. Three inputs are needed to build the image, and all
are produced locally by `scripts/prepare-vendor-ramdisk.sh` (or by the GKI
checkout):

1. **GKI 6.6 source** — checkout `android15-6.6` at `aa8f225d` into `gki/`
   and apply `patches/gki-modified-files/` (the file list is
   `patches/modified-files.list`).
2. **AOSP emulator vendor HALs** — the pure-software KeyMint, gatekeeper,
   health, power, power.stats, vibrator, dumpstate and Bluetooth HCI HALs
   plus their libraries, extracted from the Android 15 arm64 emulator
   `vendor.img` (Apache-2.0).  The Bluetooth HAL is pointed at
   `/dev/stpbt` through `vendor.ser.bt-uart`. The script copies them into
   `device/nikel/vendor-ramdisk/{bin/hw,lib64}`.
3. **SELinux precompiled policy** — compiled from the GSI's platform CIL
   with the host `secilc`; the script writes `precompiled_sepolicy` and the
   three hash files into `device/nikel/vendor-ramdisk/etc/selinux`.

The official stock ROM backup (`system.ext4.win000/001`) is also a local input
for firmware and reference blobs; extract it into an untracked directory
(e.g. `stock-system/`). Proprietary firmware is never committed.

Environment variables (defaults in parentheses):

```
ANDROID_SDK_ROOT   (~/Android/Sdk; uses system-images/android-35/default/arm64-v8a/vendor.img)
GSI_IMG            (./lineage-22.2-20250621-UNOFFICIAL-gsi_arm64_vN.img)
```

## Build

```sh
export PATH=$HOME/toolchain/clang-prebuilt/clang-r510928/bin:$PATH
export GSI_IMG=/path/to/lineage-22.2-20250621-UNOFFICIAL-gsi_arm64_vN.img
export ANDROID_SDK_ROOT=$HOME/Android/Sdk

scripts/prepare-vendor-ramdisk.sh   # HALs + SELinux policy
./build.sh                          # kernel + modules + boot image
```

Result: `out/boot-ramlog-mmc.img` (with the MSDC fix) and
`out/boot-ramlog.img`. The image must stay below 16 MiB (p21).

## Flash

```sh
scripts/flash-boot.sh out/boot-ramlog-mmc.img   # waits for TWRP over adb
```

The phone must be in TWRP (Power ~10 s, then Vol Up + Power). The script
writes p21 and reboots. `/data` must keep its ext4 `verity` ro-compat bit
(`0x807b`); `scripts/set-data-verity.sh` and `docs/` cover the recovery.

## Working with the hardware

```sh
adb shell nikel-hw.sh status
adb shell nikel-hw.sh flashlight on|off|both|cold|warm|forced
adb shell nikel-hw.sh buttonlight on|off
adb shell nikel-hw.sh vibrate 300
```

The sensor IIO ABI and the sensor-HAL contract are in
`docs/SENSORS-HAL-PLAN.md`. The GPU/UI situation is in `docs/GPU-PLAN.md`.

## AI contribution

This project is a human–AI collaboration. The AI assistant wrote the
first-stage init, the device-tree changes, the kernel drivers, the HAL
packaging and most of the documentation, and operated the build/flash/test
loop; the human owned the hardware, constraints, priorities and review.
The exact scope, model and per-file list are in `AI-ATTRIBUTION.md`.

## Licensing

Original code is GPL-2.0 (to match the kernel); the full text is in
`LICENSE`. Third-party components and references are listed in
`NOTICE.md`. No proprietary vendor blobs, no Google/LineageOS images and no
build artifacts are redistributed here.
