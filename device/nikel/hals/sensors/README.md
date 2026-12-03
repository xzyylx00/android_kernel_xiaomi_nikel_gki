# nikel sensors HAL (AIDL V3)

Vendor AIDL implementation of `android.hardware.sensors.ISensors/default` for
the MT6797 nikel, backed by the working BMI160 / YAS537 / LTR570-family IIO
drivers.

**Status (2026-12-03): built and staged, not yet device-tested.**  The phone
went offline (battery) before the runtime phase.  The build is complete and the
vendor tree is staged under `handoff/gpu/2026-12-03/sensors/`.

## Interface version

- AIDL interface: `android.hardware.sensors.ISensors` **version 3**
- `getInterfaceVersion()`: `3`
- Interface hash: `8cdc9f2ea08fd57e6c60a600fea28a51a2ff12f9`
- The hash is exactly the one embedded in the GSI's
  `/system/lib64/android.hardware.sensors-V3-ndk.so`.
- V3's method set is identical to V2.  The only API addition in this AOSP tree
  is `SensorType::MOISTURE_INTRUSION = 43`.  There are no V3-only methods, so
  no FMQ/API gap exists at the method level.

The AOSP checkout only freezes `aidl_api/android.hardware.sensors/{1,2}`; the
build script generates version 3 from the current AIDL sources with
`-v 3 --hash=8cdc...`.  See "AIDL V3 generation" below.

## Sensors

| Handle | Android type | IIO device | Attributes | Unit conversion |
|---|---|---|---|---|
| 1 | `ACCELEROMETER` (1) | `iio:device0` (`bmi160`) | `in_accel_{x,y,z}_raw`, `in_accel_scale` | `raw * 0.000598` m/s² |
| 2 | `MAGNETIC_FIELD` (2) | `iio:device1` (`yas537`) | `in_magn_{x,y,z}_raw`, per-axis `in_magn_*_scale` | `raw * scale * 100` µT |
| 3 | `GYROSCOPE` (4) | `iio:device0` (`bmi160`) | `in_anglvel_{x,y,z}_raw`, `in_anglvel_scale` | `raw * 0.001065` rad/s |
| 4 | `LIGHT` (5) | `iio:device2` (`ltr579`) | `in_illuminance_input` or `_raw` | raw × scale, lux |
| 5 | `PROXIMITY` (8) | `iio:device2` (`ltr579`) | `in_proximity_input` or `_raw` | near = 0 cm, far = 10 cm |
| 6 | `AMBIENT_TEMPERATURE` (13) | `iio:device1` (`yas537`) | `in_temp_input` | milli-°C → °C |

Handles are stable across HAL restarts.  Reporting modes:

- accel / gyro / mag / light: continuous.
- proximity / temperature: on-change.

`fifoReservedEventCount = fifoMaxEventCount = 0` (no batching).  Sampling
periods are clamped to the advertised `minDelayUs`/`maxDelayUs`; requested
`maxReportLatencyNs` is ignored because there is no FIFO.

### Design notes

- **No `/dev/iio:device*` access and no IIO buffer/trigger.**  The kernel
  exposes all raw attributes as root:root 0644, so the HAL keeps one fd per
  attribute and `pread()`s them.  This works as the `system` user and avoids
  IIO buffer lifetime/trigger ownership problems.
- **Android coordinate convention:** the DT mount matrix is the identity
  matrix, so the HAL reports the sensor axes unchanged.  If a unit needs a
  rotation, add it in `Sensors::BuildEvent()`.
- **Magnetometer:** YAS537's IIO scale is gauss/LSB; Android wants µT, so the
  scale is multiplied by 100 at open time.
- **Proximity:** the LTR579 PS count increases as an object gets closer.  The
  HAL reports `0.0` cm when `in_proximity_raw >= in_proximity_threshold`
  (default 150) and `maxRange` (10 cm) otherwise.  The threshold can be
  overridden by a driver attribute `in_proximity_threshold` if one exists.
  This is a near/far mapping, not a calibrated distance.
- **Timestamps:** `CLOCK_BOOTTIME`, matching
  `SystemClock.elapsedRealtimeNanos()`.
- **Flush:** writes a `META_DATA` / `META_DATA_FLUSH_COMPLETE` event when the
  sensor is active; returns service-specific `ERROR_BAD_VALUE` otherwise,
  matching the AOSP default HAL.
- **Unsupported:** direct channels, data injection and non-NORMAL operation
  modes return `EX_UNSUPPORTED_OPERATION`.  There are no wake-up sensors, so
  no `libpower` wake lock is held.
- **Callback:** `initialize()` stores `ISensorsCallback` and links a binder
  death recipient; if the framework dies the poll loop stops and the service
  exits on its own.

## Build

Host only; no device needed:

```sh
./device/nikel/hals/sensors/build-sensors.sh
```

Outputs:

```
build-gpu/sensors/bundle/vendor/bin/hw/android.hardware.sensors-service.nikel
build-gpu/sensors/bundle/vendor/etc/init/android.hardware.sensors-service.nikel.rc
build-gpu/sensors/bundle/vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml
build-gpu/sensors/bundle/test/android.hardware.sensors-service.nikel-runtime
build-gpu/sensors/bundle/test/sensors_hal_smoke
build-gpu/sensors/bundle/test/sensors_hal_smoke-runtime
build-gpu/sensors/bundle/artifacts.txt
```

The binary is aarch64, NDK r27c, `android-35`, `c++_static`, and links only
`libbinder_ndk.so`, `libcutils.so`, `libutils.so`, `liblog.so`, `libm.so`,
`libdl.so`, `libc.so`.  It does **not** link `libfmq.so` (see the ABI note).

### AIDL V3 generation

```sh
aidl --lang=ndk --structured --stability=vintf -v 3 \
     --hash=8cdc9f2ea08fd57e6c60a600fea28a51a2ff12f9 \
     -I AOSP/hardware/interfaces/sensors/aidl \
     -I AOSP/hardware/interfaces/common/aidl \
     -I AOSP/hardware/interfaces/common/fmq/aidl \
     -h <gen> -o <gen> \
     AOSP/hardware/interfaces/sensors/aidl/android/hardware/sensors/*.aidl
```

The generated `ISensors.h` is checked for `version = 3` and the hash above.
`android.hardware.common` is generated from its frozen v2 API and
`android.hardware.common.fmq` from its frozen v1 API.

### FMQ ABI note (important)

The GSI's `libfmq.so` is built with the platform libc++ (`std::__1`).  The NDK
build uses `std::__ndk1`.  `EventFlag::createEventFlag()` takes
`std::atomic<uint32_t>*`, and `details::logError()` takes `std::string`, so the
mangled names differ and linking the prebuilt `libfmq.so` fails with undefined
symbols such as:

```
android::hardware::EventFlag::createEventFlag(std::__ndk1::atomic<unsigned int>*, ...)
android::hardware::details::logError(std::__ndk1::basic_string<...> const&)
```

The HAL therefore compiles `AOSP/system/libfmq/EventFlag.cpp` into the binary
and provides the non-template `details::logError/check/errorWriteLog` helpers
in `src/FmqCompat.cpp`.  The FMQ ring buffer, event flag word and futex protocol
are unchanged; only the C++ symbol ABI is local to this binary.  This is a
build-time workaround, not a wire-protocol change.

## Deploy and test

Once the phone is available:

```sh
./device/nikel/hals/sensors/deploy.sh
./device/nikel/hals/sensors/test.sh
```

`deploy.sh` pushes the binary, rc and VINTF fragment, then starts the HAL
manually with `nohup`.  It never reboots, never restarts `system_server` or
zygote, and never touches other services.

`deploy.sh --runtime` pushes and starts
`android.hardware.sensors-service.nikel-runtime` instead.  This is the same
code built without `BINDER_STABILITY_SUPPORT`, so it registers with the
local/system stability and servicemanager accepts it on an already-booted
device.  It is for direct testing with `sensors_hal_smoke-runtime`; the
framework still requires the VINTF fragment at boot.

### Runtime binding requires a boot

`servicemanager` validates VINTF-stable AIDL registrations in
`ServiceManager::addService()` via `meetsDeclarationRequirements()` →
`isVintfDeclared()`.  That calls `VintfObject::getDeviceHalManifest()`, which
caches the device manifest in `mDeviceManifest`; the cache is invalidated only
when the APEX info file mtime changes
(`system/libvintf/VintfObject.cpp`).  Adding
`/vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml` at
runtime therefore does **not** make the service declared, and
`AServiceManager_addService()` fails with a VINTF declaration error.  The init
rc is likewise parsed only at boot.

Consequences:

- `deploy.sh` will push everything and attempt the manual start.
- Until the next boot with the staged files, `service check
  android.hardware.sensors.ISensors/default` is expected to fail.
- The hard blocker is a **reboot**, not the HAL code.  `deploy.sh` exits 3 in
  that case and prints the reason; it does not reboot.
- Even a runtime system-stability service (which can register) is ignored by
  sensorservice: `AidlSensorHalWrapper::connect()` calls
  `AServiceManager_isDeclared()` first.  Use the direct smoke client for
  no-reboot HAL validation.
- For gpu016, install the staged files in the vendor ramdisk (see below) and
  boot.  Then `test.sh` should find the service, and sensorservice should bind.

Staged vendor tree:

```
handoff/gpu/2026-12-03/sensors/vendor/bin/hw/android.hardware.sensors-service.nikel
handoff/gpu/2026-12-03/sensors/vendor/etc/init/android.hardware.sensors-service.nikel.rc
handoff/gpu/2026-12-03/sensors/vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml
```

The existing `/vendor` graphics/audio/appwidget/touch files are not modified;
the deploy script only adds/replaces the three sensors files above.

## Verification (after boot / on device)

```sh
service check android.hardware.sensors.ISensors/default
cmd sensorservice get-sensor-list
dumpsys sensorservice
cmd sensorservice activate 1      # accel
cmd sensorservice listen 1        # prints samples
```

The standalone smoke client bypasses sensorservice and checks the HAL directly:

```sh
adb push build-gpu/sensors/bundle/test/sensors_hal_smoke /data/local/tmp/
adb shell chmod 0755 /data/local/tmp/sensors_hal_smoke
adb shell /data/local/tmp/sensors_hal_smoke 8
```

It prints the interface version/hash, the sensor list, then accel/mag/light/
proximity/temperature events read from the Event FMQ.  Exit code 0 means at
least one event was received; exit code 2 means the service existed but no
events arrived.

## SELinux

The device is currently permissive.  If a vendor policy is added later, the
`system` domain needs read access to the three IIO device directories and their
`in_*` attributes, permission to add the `android.hardware.sensors.ISensors`
service, and execute access to the binary.  The rc currently relies on the
permissive boot like the other nikel vendor HALs.

## Known limitations

- Polling sysfs, not the IIO buffer/trigger.  At 200 Hz this is a few hundred
  `pread()` calls per second; it is sufficient for bring-up.
- No hardware FIFO, batching, wake-up sensors, direct channels or data
  injection.
- Proximity is near/far only; the raw threshold is hardware/placement
  dependent.
- Magnetometer values are uncalibrated (no hard/soft-iron calibration).
- Temperature is exposed from the YAS537 die; it is not a calibrated ambient
  sensor.
- The HAL reports the DT identity mount matrix; a board-specific rotation can
  be added later if the framework shows the axes are wrong.
