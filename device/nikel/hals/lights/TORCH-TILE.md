# Torch tile vs. Lights HAL — nikel / Android 15

## Short answer

The stock Android 15 Quick Settings flashlight tile **cannot** use this Lights
HAL. It requires a camera provider HAL. The Lights `CAMERA` light added here
only serves a privileged app or a custom tile that talks to `LightsManager`.

## Stock tile path

```
SystemUI FlashlightTile
  -> FlashlightControllerImpl
     - requires PackageManager.FEATURE_CAMERA_FLASH
     - CameraManager.getCameraIdList()
     - needs FLASH_INFO_AVAILABLE == true and LENS_FACING == LENS_FACING_BACK
  -> CameraManager.setTorchMode(cameraId, on)
  -> CameraService::setTorchMode
  -> CameraFlashlight / CameraProviderManager
  -> android.hardware.camera.provider.ICameraProvider
  -> ICameraDevice.setTorchMode(boolean)
```

Torch does not require opening a camera session. The provider is discovered
from the device VINTF manifest through
`getDeclaredInstances("android.hardware.camera.provider.ICameraProvider")`, and
the service must register as
`android.hardware.camera.provider.ICameraProvider/internal/0`.

## What this HAL does

`android.hardware.light.ILights/default` exposes:

- `BUTTONS` / `KEYBOARD` -> `/sys/class/leds/button-backlight/brightness`
- `CAMERA` -> `/sys/class/leds/flashlight/brightness` (LM3643)

`LightsService` will list the `CAMERA` light. A privileged app with
`CONTROL_DEVICE_LIGHTS` can set it through `LightsManager`, and a custom QS tile
could call that app. The stock tile still calls `CameraManager`, gets
`mTorchAvailable=false` (no camera provider), and never reaches the Lights HAL.

Caveat: `CAMERA` is also the framework's camera-privacy-indicator type. On a
ROM with the camera privacy light enabled, system_server may drive the LM3643
when a camera is active. Use `--without-camera` if that is not wanted.

## Hard blocker for the stock tile

There is no `android.hardware.camera.provider` service and no VINTF entry on
the device (`dumpsys media.camera`: 0 camera devices; no
`android.hardware.camera.flash` feature). Until a camera provider exists, the
stock tile is unavailable regardless of the Lights HAL.

## Minimal path (separate agent)

A torch-only AIDL camera provider is feasible without a full camera stack:

1. `BnCameraProvider`:
   - `getCameraIdList()` -> one id (`device@1.1/internal/0`)
   - `getCameraDeviceInterface()` -> `BnCameraDevice`
   - `setCallback`, `getVendorTags`, `notifyDeviceStateChange`,
     `getConcurrentCameraIds`, `isConcurrentStreamCombinationSupported` no-op
2. `BnCameraDevice`:
   - `getCameraCharacteristics()` returns valid `camera_metadata_t` with at
     least `ANDROID_FLASH_INFO_AVAILABLE=TRUE` (1) and
     `ANDROID_LENS_FACING=LENS_FACING_BACK` (1); add
     `ANDROID_INFO_SUPPORTED_HARDWARE_LEVEL=LIMITED` and
     `ANDROID_REQUEST_AVAILABLE_CAPABILITIES={BACKWARD_COMPATIBLE}`.
   - `setTorchMode(bool)` writes 255/0 to
     `/sys/class/leds/flashlight/brightness` and calls
     `callback->torchModeStatusChange(...)`.
   - `open()` and streaming may return unsupported; torch still works.
3. Register `android.hardware.camera.provider.ICameraProvider/internal/0`.
4. VINTF fragment for `android.hardware.camera.provider` v1,
   `ICameraProvider/internal/0`.
5. Feature XML: `android.hardware.camera.flash` (do not add
   `android.hardware.camera` unless camera apps should see it).
6. Init rc: `class hal`, `user cameraserver`, `group system camera`,
   `capabilities SYS_NICE`.
7. Vendor libs from VNDK v33: camera provider/device/common/metadata V1-ndk,
   `libcamera_metadata.so`, `libbinder_ndk.so`, plus existing libbase/libutils/
   libcutils/liblog.
8. Pack into the vendor ramdisk and rebuild the boot image.

This is the Plan A in `docs/BUTTONS-TORCH-2026-12-03.md`; it is being handled
by a separate camera-provider agent, not by this Lights HAL.
