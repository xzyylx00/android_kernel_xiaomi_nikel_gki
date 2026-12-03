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
