# Sensors HAL plan (BMI160 / YAS537 / LTR579)

Status: **kernel side working, framework HAL not implemented.**  Android has no
`android.hardware.sensors` service yet, so apps cannot see the sensors even
though the IIO devices work.

This document records the verified kernel ABI and the exact HAL contract so
the HAL can be written on a machine that has the NDK.

## 1. Verified IIO ABI (on-device)

| Sensor | IIO device | Sysfs attributes | Sample |
|---|---|---|---|
| BMI160 accelerometer | `/sys/bus/iio/devices/iio:device0` (`name=bmi160`) | `in_accel_{x,y,z}_raw`, `in_accel_scale=0.000598` (m/s²/LSB), `in_accel_sampling_frequency` | raw (-741, 401, 17104) → ≈ (-0.44, 0.24, 10.23) m/s² |
| BMI160 gyroscope | same device | `in_anglvel_{x,y,z}_raw`, `in_anglvel_scale=0.001065` (rad/s/LSB) | raw (-7, -12, 5) → ≈ (-0.0075, -0.0128, 0.0053) rad/s |
| YAS537 magnetometer | `iio:device1` (`name=yas537`) | `in_magn_{x,y,z}_raw`, per-axis `in_magn_*_scale=0.00001`, `in_temp_input` (milli-°C) | raw (-8700, -29444, -136800) → ≈ (-0.087, -0.294, -1.368) G; 23200 → 23.2 °C |
| LTR579 ALS / proximity | `iio:device2` (`name=ltr579`) | `in_illuminance_raw` (lux-ish raw), `in_proximity_raw` | 4 lux raw, 75 proximity raw |

`iio:device0` also exposes `in_mount_matrix` (`1, 0, 0; 0, 1, 0; 0, 0, 1`),
which is the identity matrix: the DT mount matrix is empty, so the HAL must
apply the Android coordinate convention itself.

Polling can use `read()` on the raw attributes or, preferably, the IIO buffer
(`buffer0`, `scan_elements`) with a trigger.  The kernel config already has
`CONFIG_IIO_BUFFER`, `CONFIG_IIO_TRIGGERED_BUFFER` and the sensors drivers
built as loadable modules in `/vendor/lib/modules`.

## 2. Android sensor types and handles

Suggested mapping (handles are arbitrary but must be stable):

| Android type | Value | Sensor | Handle |
|---|---|---|---|
| `SENSOR_TYPE_ACCELEROMETER` | 1 | BMI160 accel | 1 |
| `SENSOR_TYPE_MAGNETIC_FIELD` | 2 | YAS537 | 2 |
| `SENSOR_TYPE_GYROSCOPE` | 4 | BMI160 gyro | 3 |
| `SENSOR_TYPE_LIGHT` | 5 | LTR579 ALS | 4 |
| `SENSOR_TYPE_PROXIMITY` | 8 | LTR579 PS | 5 |
| `SENSOR_TYPE_AMBIENT_TEMPERATURE` | 13 | YAS537 temp | 6 (optional) |

Units are fixed by the Android API: accel m/s², gyro rad/s, mag µT (convert
gauss ×100), light lux, proximity cm, temperature °C.

## 3. HAL contract

The emulator image proves two viable shapes; both are **vendor AIDL** in
Android 15:

1. **Direct AIDL service** — implement `android.hardware.sensors.ISensors`
   (version 2) + `ISensorsCallback` with `libbinder_ndk`, register
   `android.hardware.sensors.ISensors/default`.  Simplest for one vendor.
2. **Multihal sub-HAL** — implement the HIDL 2.1 sub-HAL C ABI
   (`sensorsHalGetSubHal` / `sensorsHalGetSubHal_2_1`) and let
   `android.hardware.sensors-service.multihal` host it.  This is what the
   emulator vendor image uses; it needs the AOSP headers
   `hardware/interfaces/sensors/2.1/default/include/sensors.h`.

Either way the service must implement:

- `getSensorsList()` — the table above with `maxDelay`, `minDelay`,
  `fifoMaxEventCount`, `flags` (e.g. `SENSOR_FLAG_CONTINUOUS_MODE` for
  accel/gyro/mag/light, `SENSOR_FLAG_ON_CHANGE_MODE` for proximity).
- `initialize(fmq, callback)` — set up the event FMQ (`libfmq`).
- `activate(handle, enable)` — start/stop the IIO buffer for that device.
- `batch(handle, samplingPeriodNs, maxReportLatencyNs)` — clamp to the IIO
  sampling frequencies (`in_*_sampling_frequency`).
- `flush(handle)` — enqueue a `META_DATA_FLUSH_COMPLETE` event.
- `poll()` reads the IIO buffer and writes `sensors_event_t` records into the
  FMQ (104-byte struct: `version`, `sensor`, `type`, `timestamp` ns,
  `u64 data[4]`), converting raw values with the scales above.
- Register `ISensorsCallback` death handling; hold a `libpower` wakelock only
  while active if the sub-HAL path is used.

## 4. Build requirements (not installed on this host)

| Item | Approx. size |
|---|---|
| Android NDK r27+ | 0.7 GB download / 4 GB installed |
| `aidl` build-tool (SDK build-tools 35) | 60 MB |
| AOSP `hardware/interfaces/sensors` headers (for the multihal sub-HAL) | < 5 MB |

No large download is possible from the bring-up host, so this HAL was not
built.  On a machine with the NDK:

```
$ANDROID_NDK/build/cmake/android.toolchain.cmake -DANDROID_ABI=arm64-v8a \
    -DANDROID_PLATFORM=android-35
```

link against the GSI's `libbinder_ndk.so`, `libfmq.so`, `libbase.so`,
`libcutils.so`, `liblog.so` (already in `/vendor/lib64` for the other HALs),
and the generated `android.hardware.sensors-V2-ndk.so`.

## 5. Install / VINTF

- binary: `/vendor/bin/hw/android.hardware.sensors-service.nikel`
- libraries: `/vendor/lib64/`
- init rc: class `hal`, `user system`, `group system`, `stdio_to_kmsg`
  (the SELinux domain is `init` until a vendor policy exists, permissive boot)
- manifest fragment in `/vendor/etc/vintf/manifest.xml`:

```xml
<hal format="aidl">
    <name>android.hardware.sensors</name>
    <version>2</version>
    <fqname>ISensors/default</fqname>
</hal>
```

The framework compatibility matrix (`compatibility_matrix.202404.xml`) marks
`android.hardware.sensors` V2 as **optional**, so a missing or newer version
does not block boot.

## 6. Verification

```
adb shell service check android.hardware.sensors.ISensors/default
adb shell dumpsys sensorservice
adb shell cmd sensorservice get-sensor-list
adb shell cmd sensorservice activate 1      # accel
adb shell cmd sensorservice listen 1        # prints samples
```

Caveat: `system_server` is currently stuck in `StartDisplayManager` waiting
for SurfaceFlinger (no GLES), so `dumpsys sensorservice` only works once the
UI userspace is available; the service registration can still be checked with
`service check`.
