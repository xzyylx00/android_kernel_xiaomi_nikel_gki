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

## Connectivity (Wi-Fi / Bluetooth)

Status: **CONNSYS, BTIF, WMT and STP work; the Bluetooth transport comes up
from ROM firmware.  A working BT stack still needs the ROM patch, whose
download wedges the AP.**  Wi-Fi is not started.

### What works

- `nikel_consys.ko` powers CONNSYS up: PMIC rails (VCN18/28/33), the SPM
  handshake, RGU reset, CONN AXI bus protect and the CONNMCU_BUS gate.  The
  MCU reports chip id 0x0279.
- `nikel_btif.ko` exposes `/dev/btif`; BTIF and DMA IRQs 31/32/33 are routed
  through the MTK sysirq and request successfully.  The clock shim uses
  MTK's real semantics (CLR enables, SET disables) and `clock_is_on()`
  reports 0 so the vendor driver actually enables its gates.
- `nikel_wmt.ko` / `nikel_stp_bt.ko` load from `late-init`; `/dev/stpbt`
  exists and HIF is BTIF.  The chip answers the version check
  (`SOC_CONSYS.E1`, 0x8a00, patch suffix `_e1`).
- Skipping the patch lets WMT complete from ROM firmware:
  `WMT turn on BT OK!`, `Now it's in MTK Bluetooth Mode`, `STP is ready!`.
  The FM-strap step answers with a different trailing byte and is now
  non-fatal.  `BT_close` keeps the WMT BT function powered so re-opening
  works (CONNSYS otherwise needs a full power cycle).
- An HCI Reset written to `/dev/stpbt` is transmitted (TX DMA interrupts
  fire, STP ACK returned) but the ROM sends no HCI payload: the Bluetooth
  HCI implementation lives in the ROM patch.

### Current blocker

Downloading the stock ROM patch still wedges the AP once the transfer
completes.  Diagnosis with EMERG breadcrumbs and pstore:

- the downloader reaches the final fragment and waits for an ACK the chip
  does not send; synthesising that ACK reports `frag 212/212` but the AP
  then stalls, so the synthetic ACK was removed;
- bounding the RX DMA hardirq, driving it from the RPT/WPT pointers instead
  of the stale VALID_SIZE, resynchronising on a bogus delta, capping the
  interrupt count, and delaying + re-enabling the BTIF clock after the
  transfer did not prevent the stall;
- this points at the patched MCU stalling the AP's bus rather than at the
  driver's ring handling.

The RF calibration event (opcode `0x14`) carries **378 bytes on the patched
firmware**; the vendor driver reads six and leaves the rest in the STP queue.
That flush was missing and is now implemented, but the post-patch stall
remains.

The mainline owner now **builds on 6.6** as `nikel_consys_stp.ko`
(`connectivity/mainline/`): reserved-memory helpers, PM-domain shims, the
MT6351 register header, `from_timer`, `bin_attribute` and
`platform_irq_count` were adapted, `CONFIG_BT`/`cfg80211`/`mac80211` are
enabled as modules, and the owner is packaged in the vendor ramdisk (not
loaded yet).

### Mainline Bluetooth HCI (working)

The mainline CONSYS owner now runs on 6.6 and replaces the vendor WMT stack:

- DT node `consys@10001340` with `mediatek,bt-hci`,
  `mediatek,one-shot-wmt-negotiate`, the power/chip-id/reset probes, one
  `memory-region`, the BTIF/DMA windows and explicit `spm`/`infra` windows.
- The owner runs the MT6797 SPM CONN sequence itself (PWR_ON/ACK,
  clock/ISO/reset, AXI protect).  `mtk_pm_domain_confirmed_off` deliberately
  leaves the bootloader's live CONN island intact; cycling it loses the
  chip-ID window.
- VCN18/VCN28/VCN33 BT/WiFi are now real MT6351 rails in the extended
  `mt6351-usb` driver (table voltage selectors plus regmap enable), not
  fixed-regulator stubs.
- The top RGU exposes the MT6797 reset controller (`#reset-cells`, status
  callback); CONMCU reset id 12 is linked to the owner.
- Chip ID reads `0x0279` after ~20 ms; nikel's EMI control1 is
  `0x04600460`; MCU ACR and reset release complete; WMT negotiation reaches
  phase DONE and starts the persistent STP task-0 link.
- `nikel_stpbt.ko` exposes `/dev/stpbt` over
  `mt6797_consys_bt_attach` / `mt6797_consys_bt_send`.

Verified on device:

```
HCI Reset            -> 04 0e 04 01 03 0c 00
Read Local Version   -> 04 0e 0c 01 01 10 00 08 00 00 08 46 00 00 00
Read BD_ADDR         -> 04 0e 0a 01 09 10 00 01 79 02 46 00 00
```

The vendor `nikel_wmt` / `nikel_stp_bt` modules are no longer loaded.

The Android 15 Bluetooth AIDL HAL is now installed from the emulator
vendor image as
`/vendor/bin/hw/android.hardware.bluetooth-service.default` with
`vendor.ser.bt-uart=/dev/stpbt`; it registers
`android.hardware.bluetooth.IBluetoothHci/default` and the vendor VINTF
manifest declares it.  The service starts and passes the VINTF check.
End-to-end stack bring-up still depends on the framework starting
(`zygote64`/`system_server` are currently blocked by the missing GLES UI
path), so the HAL has not yet been initialized by the Bluetooth app.

### Hardening carried in this tree

- RX DMA / BTIF PIO hardirq loops are bounded; zero-length or oversized
  ring deltas no longer spin with interrupts disabled.
- WMT/BTIF bulk hex and register dumps are disabled — dumping them from
  IRQ context deadlocked the 6.6 console.
- CONNSYS SPM/AXI handshake polls are time-bounded.
- Firmware buffers use `kvzalloc`/`kvfree`; the old in-place `cred->fsuid`
  mutation was removed.
- STP CRC mismatches are logged and tolerated; the serial console is used
  without the slow framebuffer console, and lockup detectors are enabled.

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
