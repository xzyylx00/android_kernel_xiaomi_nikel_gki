# nikel GKI 6.6 — technical handoff

Current state, constraints and the hardware findings behind them. Build and
flash instructions are in `README.md`; device/kernel compatibility is in
`compatibility.json`.

## Constraints

- The stock GSI on p27 is **never written**: it is mounted read-only at
  `/system_raw`, and the boot root is an overlayfs with a tmpfs upper layer.
  First-stage edits (`surfaceflinger.rc`, `apexd.rc`, `vold.rc`,
  `audioserver.rc`) are created there, not on p27.
- The kernel is **GKI with an unmodified KMI**. Board support is device tree
  plus loadable modules in the boot ramdisk; no vendor partition exists, so
  `/vendor` is the ramdisk rootfs.
- The boot image uses the **old MTK/Android v0 header**, page 2048, and must
  stay below 16 MiB (`p21`).
- SELinux runs **permissive**: the GSI ships no vendor policy, so the vendor
  HALs execute in the `init` domain.

## Boot chain

LK loads `p21` (`out/boot-ramlog-mmc.img`): `Image.gz` + DTB, an initramfs
with the first-stage init and the `/vendor` tree, no second stage.
`device/nikel/pack_boot.py` writes the header with the stock field values
(kernel `0x40080000`, ramdisk `0x45000000`, second `0x40f00000`, tags
`0x44000000`, name `V10.2.2.0.MBFCN`, cmdline `bootopt=64S3,32N2,64N2`);
`NIKEL_BOOT_REF` can clone a different header.

`init-probe.c` is the first-stage init.  It mounts proc/sys/dev, brings up
the display, mounts the metadata/data partitions, populates `/vendor`,
loads the modules, prepares the APEX bootstrap, starts `adbd`, and hands
over to the GSI's `/system/bin/init`.

Two MTK quirks matter:

- **f_fs replay:** after `adbd` reopens `ep0`, the kernel replays the
  `BIND`/`ENABLE` requests once; the gadget driver gates that replay so the
  host sees a consistent adb interface.
- **Adbd payload:** the GSI's apexd cannot activate the `com.android.adbd`
  APEX from the read-only system image, so the raw ext4 payload is staged at
  `/data/nikel/adbd.img` and mounted at `/apex/com.android.adbd` early.
  The payload must be present for `adb` to work.

## Display

LK leaves DSI0, the PHY, the panel (`nt35532_fhd_boe_vdo_lcm`) and the
backlight running, but stops RDMA0.  The first stage re-initialises RDMA0
and the MMSYS routes through `/dev/mem` and registers `simple-framebuffer`
over LK's buffer (`0x5e605000`, 1080x1920, stride 4320, a8r8g8b8).  fbcon
then draws the kernel console on the panel.

There is no composer/gralloc and no GLES driver, so SurfaceFlinger cannot
start (see `docs/GPU-PLAN.md`).

## Touch

FocalTech FT5346 at i2c address `0x38`.  The MTK i2c controller does not
complete transfers reliably on this port, so `nikel_touch.ko` bit-bangs
I2C4 on the pad pairs (GPIO238/239 first) and polls the standard FT5x06
packet into `/dev/input/event0` (multi-touch, 5 points).  The controller
driver itself is fixed separately (`mediatek,mt6797-i2c` compatible plus
`auto_restart=1`) for the other i2c devices.

## Sensors

| Sensor | Address | IIO device | Notes |
|---|---|---|---|
| BMI160 accel/gyro | 0x68 | `iio:device0` | `in_accel_*`, `in_anglvel_*`; scale 0.000598 / 0.001065 |
| YAS537 magnetometer | 0x2e | `iio:device1` | `in_magn_*`; scale 0.00001; `in_temp_input` |
| LTR579 ALS/PS | 0x53 | `iio:device2` | `in_illuminance_raw`, `in_proximity_raw` |

Drivers are modules (`bmi160_core`, `bmi160_i2c`, `yamaha-yas530`,
`nikel_alsps`) loaded by the first stage.  The Android sensors HAL is not
implemented; the verified ABI and the HAL contract are in
`docs/SENSORS-HAL-PLAN.md`.

## Charger and gauge

- **BQ24296** at i2c-8 `0x6b`: the bootloader leaves it configured but its
  watchdog expires and sets a fault.  `nikel_charger.ko` clears the faults,
  disables the watchdog, keeps charging enabled and re-clears faults
  periodically; it exposes a `power_supply`.
- **CW2015** at `0x62`: `cw2015_battery.ko` exposes capacity, voltage and
  status.  The power_supply is named `battery` so the AOSP health HAL finds
  `/sys/class/power_supply/battery`.

## Keys, LEDs, flashlight, vibrator

- **Keypad:** MT6797 keypad at `0x10010000`; `KP_MEM1..5` hold one bit per
  key (0 = pressed).  `nikel_keypad.ko` polls every 20 ms and maps the DT
  keymap (volume down).
- **Power / volume up:** MT6351 `TOPSTATUS` at `0x0220`, bit 1 = PWRKEY,
  bit 2 = HOMEKEY (wired to volume up); 0 = pressed.  `nikel_pwrkey.ko`
  polls and registers an input device with `KEY_POWER` and `KEY_VOLUMEUP`.
- **Button backlight:** GPIO252, active high (`nikel_leds.ko`,
  `/sys/class/leds/button-backlight`).  pinctrl cannot be used because the
  USB-C pinctrl block claims the pad.
- **Flashlight:** TI LM3643 at i2c-8 `0x63` (`strobe_main`), HWEN on
  GPIO140.  LED1 is the cold die and LED2 the warm die; the LED device
  drives both, and `cold`/`warm` attributes drive one die at a time
  (`nikel_flashlight.ko`, `/sys/class/leds/flashlight`).
- **Vibrator:** MT6351 `LDO_VIBR_CON0` (`0x0a3a`, bit 1 enable) and
  `VIBR_ANA_CON0` (`0x0ae6`, bits 8..10 voltage) through the pwrap regmap;
  `nikel_vibrator.ko` exposes `/sys/class/timed_output/vibrator/enable`
  (duration in ms).

PMIC access is regmap/pwrap and may sleep, so it is only done from process
context (delayed work / sysfs), never from a timer softirq.  Breaking that
rule caused a panic when the vibrator timer tried to switch the motor off.

`/vendor/bin/nikel-hw.sh` wraps all of the above for adb testing.

## Userspace and HALs

- Full `apexd`, `vold`, `netd` and `zygote` start; `system_server` runs but
  blocks in `StartDisplayManager` waiting for the GLES-less SurfaceFlinger.
- **KeyMint + gatekeeper** are the pure-software AOSP implementations from
  the emulator vendor image.  `keystore2` connects and
  `keystore_cli_v2 generate/list/delete` succeed.  KeyMint deadlocks in
  `GetVendorPatchlevel()` unless the vendor build.prop defines
  `ro.vendor.build.security_patch`, because the keymaster helper waits for
  the property to *exist*.
- Health (AIDL v3), power (v5), power.stats (v2), vibrator (v2, stub) and
  dumpstate (v1) HALs are packaged in `/vendor`; `healthd` reports the gauge.
  The HALs run in the `init` domain under permissive SELinux.
- Sensors, audio, camera, Wi-Fi/BT and GNSS HALs are not implemented.

## /data and fs-verity

`/data` (p29) is ext4 with the `verity` ro-compat bit set
(`s_feature_ro_compat = 0x807b`, UUID `b26061b6-1db8-475e-b4c4-156a4f3d1398`).
If the group-descriptor checksums ever need repair: clear the verity bit
(`0x7b`), run `e2fsck -f -y` from TWRP, then restore `0x807b`.
`scripts/set-data-verity.sh` does the bit update without touching the rest of
the superblock.

## GKI / GSI compatibility

- No KMI/ABI file is modified; the deltas in `patches/gki-modified-files/`
  are board support and small behavioural fixes.  All modules load without
  symbol or vermagic errors.
- p27 is mounted read-only; the overlay upper layer is a tmpfs.  `/vendor`
  is the ramdisk rootfs and nothing overlays `/system`.
- The device manifest declares AIDL/HIDL entries with manifest version 8.0
  and target-level 7; every HAL is optional in the framework matrix.

## Verification

```sh
adb shell uname -a
adb shell getprop ro.build.version.release
adb shell service check android.hardware.security.keymint.IKeyMintDevice/default
adb shell keystore_cli_v2 generate --name=test
adb shell nikel-hw.sh status
adb shell getevent -lp
```

Flash and log-capture helpers are in `scripts/`; the persistent first-stage
log is on p28 (`scripts/capture-logs.sh` reads it from TWRP).
