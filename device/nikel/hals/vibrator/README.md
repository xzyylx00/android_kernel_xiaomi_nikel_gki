# nikel vibrator HAL (AIDL V3)

Real Android 15 vibrator HAL for nikel (MT6797, MT6351 PMIC).  It replaces
the AOSP `android.hardware.vibrator-service.example` stub, which registered
`android.hardware.vibrator.IVibrator/default` and
`IVibratorManager/default` but had no hardware backend.

## Hardware path

```
IVibrator.on(ms) / perform() / compose()
        |
        v
/sys/class/timed_output/vibrator/enable   (write duration in ms)
        |
        v
nikel_vibrator.ko  (MT6351 LDO_VIBR_CON0 0x0a3a EN, VIBR_ANA_CON0 0x0ae6 VOSEL=5)
```

The driver clamps one write to 10 s (`VIBR_MAX_MS`).  The HAL splits longer
requests into 10 s chunks and re-arms the timer from a worker thread.  `off()`
writes 0 and cancels the kernel delayed work.

The PMIC output voltage is fixed by the device tree (VOSEL=5, 2.8 V).  There
is no amplitude, frequency, always-on, or external-control hook in the kernel
interface, so those capabilities are intentionally not advertised.

## AIDL and capabilities

Built against the AOSP Android 15 `current` vibrator AIDL as frozen
**version 3**, matching the GSI client
`/system/lib64/android.hardware.vibrator-V3-ndk.so`.

`IVibrator.getCapabilities()` returns:

```
CAP_ON_CALLBACK | CAP_PERFORM_CALLBACK | CAP_COMPOSE_EFFECTS = 35
```

Supported effects: `CLICK`, `TICK`.  Composition primitives: `NOOP`, `CLICK`,
`THUD`, `SPIN`, `QUICK_RISE`, `SLOW_RISE`, `QUICK_FALL`, `LIGHT_TICK`,
`LOW_TICK` (100 ms each).  A composition is played as one vibration of the
summed delay+primitive duration, matching the AOSP reference implementation.

`IVibratorManager` exposes one vibrator (`id=1`) and does not advertise sync
or sessions because the single PMIC output cannot be prepared/deferred.

## Build

```
device/nikel/hals/vibrator/build-vibrator.sh
```

Outputs to `build-gpu/vibrator/bundle/vendor/`:

```
bin/hw/android.hardware.vibrator-service.nikel
etc/init/android.hardware.vibrator-service.nikel.rc
etc/vintf/manifest/android.hardware.vibrator-service.nikel.xml
```

The binary has no vendor shared-library dependency beyond
`libbinder_ndk.so`/`liblog.so`/`libc.so`; the V3 AIDL stubs are compiled in.
It links at build time against the Android 15 full `libbinder_ndk.so`
(`build-gpu/gralloc-prebuilt/libbinder_ndk.so`) because the interface uses
`android.os.PersistableBundle` (NDK35 symbols).  At runtime it uses the GSI's
`/system/lib64/libbinder_ndk.so`.

## Install for gpu016 (boot-time)

The current boot is a GSI with `/vendor` on the ramdisk.  Replacing the HAL
at runtime invalidates system_server's cached binder proxy and the framework
will not re-bind without a boot; do not restart system_server/zygote.

Boot-time install (already applied to the source tree):

- `device/nikel/vendor-ramdisk/bin/hw/android.hardware.vibrator-service.nikel`
- `device/nikel/vendor-ramdisk/etc/init/android.hardware.vibrator-service.nikel.rc`
- `device/nikel/vendor-ramdisk/etc/vintf/manifest/android.hardware.vibrator-service.nikel.xml`
- `device/nikel/vendor-ramdisk/etc/init/power-vibrator.rc` no longer starts the stub
- `device/nikel/vendor-ramdisk/etc/vintf/manifest.xml` no longer declares v2
- old stub binary and `android.hardware.vibrator-V2-ndk.so` removed

Rebuild the probe ramdisk/boot image with `build.sh` (no kernel source change)
and boot gpu016.

## Test

See `deploy-test.sh`:

```
./deploy-test.sh build
./deploy-test.sh stage-gpu016
# after gpu016 boot:
./deploy-test.sh test-hal
./deploy-test.sh test-framework
./deploy-test.sh save-logs
```

`test-hal` uses `idlcli vibrator on 3000` and checks
`/sys/class/timed_output/vibrator/enable` is 1 while buzzing and 0 after.
`test-framework` uses `cmd vibrator_manager feedback -f 1` and checks
`dumpsys vibrator_manager` recent vibrations.

## Known blockers

- The sysfs interface cannot change amplitude or frequency; the HAL reports
  only the capabilities the hardware actually has.
- One sysfs write is capped at 10 s; the HAL chunks longer requests, with a
  small gap at chunk boundaries.
- SELinux is permissive on this GSI.  Enforcing mode would need a
  `hal_vibrator` domain and `sysfs_timed_output` write rules.
- Runtime HAL replacement cannot make system_server re-bind; gpu016 must
  boot with the new HAL in the ramdisk.
