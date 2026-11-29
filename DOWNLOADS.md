# Download manifest — what is still needed for the Android UI

Everything below is **optional for the current state**: the kernel, display
console, touch, sensors, charger, adb and a headless `system_server` already
work. These downloads are for the graphics userspace only.

The two missing pieces are:

1. **A software GPU driver** — SurfaceFlinger's RenderEngine needs GLES
   (`SkiaGLRenderEngine`). The GSI ships ANGLE (`libEGL_angle.so`,
   `libGLESv2_angle.so`) and `libvulkan.so`, but **no Vulkan ICD** and no
   GLES driver. SwiftShader provides a software Vulkan ICD that ANGLE can
   use (or SwiftShader's own EGL/GLES).
2. **A composer + gralloc HAL** — the GSI has only the interface libraries
   (AIDL composer3, HIDL 2.4). The emulator's ranchu composer is goldfish/
   virtio-gpu-only and is not usable. A composer that presents the composed
   buffer to our RDMA/`/dev/fb0` buffer is required.

## A. Build tools (small)

| Item | Approx. size | Notes |
|---|---|---|
| Android command-line tools (`commandlinetools-linux-*.zip`) | ~150 MB | gives `sdkmanager` |
| Android NDK r27+ | ~700 MB download, ~4 GB installed | to compile SwiftShader/HAL helpers |
| Android build-tools 35 (`aidl`, `zipalign`, …) | ~60 MB | AIDL code generation |
| `lpunpack` / `simg2img` (optional) | < 5 MB | only for inspecting `super`/sparse images |

Install example:

```
sdkmanager --install "ndk;27.0.12077973" "build-tools;35.0.0"
```

## B. SwiftShader (the main download)

Upstream: <https://swiftshader.googlesource.com/SwiftShader>

| Component | Approx. size |
|---|---|
| SwiftShader source | ~1.5 GB |
| `third_party/llvm-project` (LLVM for Subzero/Reactor) | ~2.0 GB |
| `third_party/SPIRV-Tools` + headers | ~0.2 GB |
| **Total download** | **~3.5–4 GB** |
| Build workspace (`out/`, object files) | **~10–15 GB** |

Build products wanted:

- `libvk_swiftshader.so` + `vk_swiftshader_icd.json` (Vulkan ICD), **or**
- `libEGL_swiftshader.so` + `libGLESv2_swiftshader.so` (SwiftShader GLES).

Install targets on the device (in the boot ramdisk `/vendor`):

```
/vendor/lib64/hw/vulkan.swiftshader.so
/vendor/etc/vulkan/icd.d/vk_swiftshader_icd.json
# and/or
/vendor/lib64/egl/libEGL_swiftshader.so
/vendor/lib64/egl/libGLESv2_swiftshader.so
```

Properties (vendor build.prop):

```
# SwiftShader GLES directly:
ro.hardware.egl=swiftshader
# or ANGLE over SwiftShader Vulkan:
ro.hardware.egl=angle
ro.hardware.vulkan=swiftshader
debug.renderengine.backend=skiavk   # or skiagl
```

If you find a **prebuilt arm64 SwiftShader** (Vulkan ICD or EGL/GLES), it is
much smaller than the source build; anything built for Android 15 arm64 with
a compatible NDK ABI should work.

## C. Composer HAL (choose one)

### C1. HIDL 2.4 `hwc2onfbadapter` (smallest, matches the fbdev path)

- Source: AOSP `external/hwc2onfbadapter` (~1–2 MB, a handful of C++ files).
- Needs the HIDL build tooling and headers:
  - `system/tools/hidl` (hidl-gen)
  - `system/libhidl`
  - `hardware/interfaces/graphics/composer/2.4`
  - `hardware/libhardware`
- The GSI still supports HIDL composer 2.x (its compatibility matrix includes
  it), so a 2.4 service is accepted by SurfaceFlinger.

Approx. checkout for a minimal Soong/HIDL build: **20–40 GB** (the build
system and prebuilts dominate). Building inside the existing GSI/Lineage tree
is strongly preferred (0 download).

### C2. AIDL composer3 service (no HIDL, fits the NDK)

- AIDL definitions: AOSP `hardware/interfaces/graphics/composer/aidl`
  (~1–2 MB) plus `hardware/interfaces/common/aidl` and `graphics/common/aidl`.
- Generate C++/NDK stubs with `aidl --lang=ndk --structured` (build-tools).
- Implement `IComposer`/`IComposerClient`: one display, 1080×1920@60,
  client composition only; `present()` copies the client buffer to the
  RDMA/simplefb buffer (`/dev/fb0`, 0x5e605000).
- The GSI already provides `android.hardware.graphics.composer3-V*-ndk.so`,
  `libbinder_ndk`, `libui`, `libgralloctypes`; link against the device libs.
- Register a VINTF manifest fragment under `/vendor/etc/vintf/manifest.xml`
  and an init `.rc` in `/vendor/etc/init/`.

Approx. download for C2 alone: **< 0.1 GB** (AIDL files) + NDK/build-tools.

## D. gralloc / allocator

- The API-35 arm64 emulator vendor image ships a `gralloc.default.so`
  (AOSP, Apache-2.0; depends only on `liblog`, `libcutils`, `libc++`,
  `libc`). It is **not** committed here; extract it from the SDK image if
  it is useful for the allocator work.
- Install it as `/vendor/lib64/hw/gralloc.default.so` and set
  `ro.hardware.gralloc=default`.
- The kernel now has `CONFIG_DMABUF_HEAPS=y` + `CONFIG_DMABUF_HEAPS_SYSTEM=y`
  if a dmabuf-based allocator is preferred.

## E. Disk / network summary

| Path | Download | Build space |
|---|---|---|
| NDK + build-tools | ~0.8 GB | ~4 GB |
| SwiftShader source | ~3.5–4 GB | ~10–15 GB |
| Composer AIDL (C2) | < 0.1 GB | small |
| **Total (C2 route)** | **~4.5–5 GB** | **~15–20 GB free** |
| Full AOSP/Lineage tree (C1/full) | ~100–150 GB | ~100–200 GB |

This host currently has ~6 GB free on `/home`; free ~15 GB (or use an
external disk/another machine) before attempting the SwiftShader build.

## F. Sensors HAL (optional, no UI needed)

The kernel sensors work (BMI160, YAS537, LTR579 via IIO), but Android needs a
vendor `android.hardware.sensors` AIDL service (V2) to expose them to apps.
There is no generic prebuilt for sysfs/IIO in the emulator images, so this
HAL has to be written and built:

- NDK r27+ (`~0.7 GB`) + `aidl` build-tool (`~60 MB`): compile the
  `ISensors`/`ISensorsCallback` AIDL stubs and link `libbinder_ndk`.
- Implement the multihal sub-HAL contract (or a direct `ISensors` service):
  `getSensorsList`, `initialize`, `activate`, `poll`, `batch`, `flush`,
  mapping BMI160/YAS537/LTR579 IIO channels to Android sensor handles and
  the Android sensor-type coordinate conventions.
- Install under `/vendor/bin/hw/`, register in
  `/vendor/etc/vintf/manifest.xml` (`android.hardware.sensors`, version 2,
  `ISensors/default`) and add an init `.rc` (class `hal`).

This is independent of the graphics work in sections A–E and can be done on
a machine with the NDK installed.

## G. Lights / camera-torch / vibrator HALs (no downloads, local build)

The hardware itself now works (button backlight, LM3643 torch, MT6351
vibrator, PMIC keys).  Framework access still needs vendor HALs built on a
machine with the NDK + `aidl` (same toolchain as section F):

- Lights HAL (AIDL `android.hardware.lights`) mapping `BUTTONS` to
  `/sys/class/leds/button-backlight/brightness` and any notification LED.
- Vibrator HAL (AIDL `android.hardware.vibrator` V2 + `IVibratorManager`)
  writing `/sys/class/timed_output/vibrator/enable`; the emulator's HAL is
  a no-op stub.
- Flashlight/torch is exposed through the camera HAL (`setTorchMode`), so
  it needs a camera HAL with a torch node for `/sys/class/leds/flashlight`
  (or the LM3643 i2c driver).

No downloads beyond the NDK/aidl listed in section F.
