# Mesa Android vendor EGL shims (nikel)

Mesa's `-Dplatforms=android` path expects the AOSP `cutils`, `hardware` and
`nativewindow` APIs.  This directory supplies the small userspace side needed
for a vendor EGL deployment on the nikel GSI:

- `cutils_stub.cpp` — real `property_get()` via bionic
  `__system_property_get()`, plus the atrace no-ops.
- `hardware_stub.cpp` — `hw_get_module()` returns `-ENOENT`; there is no
  vendor gralloc HAL on this unit, so Mesa/u_gralloc falls back cleanly.
- `nativewindow_stub.cpp` — the ten `ANativeWindow_*` entry points used by
  `src/egl/drivers/dri2/platform_android.c`, mirroring AOSP
  `frameworks/native/libs/nativewindow/ANativeWindow.cpp`.  The internal
  `ANativeWindow` struct/inline helpers come from AOSP `system/window.h`.

`device/nikel/graphics/build-mesa-android.sh` copies these over Mesa's
`src/android_stub/*_stub.cpp`, builds the Android platform with
`-Dandroid-stub=true`, and links the stub libraries statically into
`libEGL_mt6797.so` (with `--exclude-libs,ALL` so they do not interpose on
Android's own libs).

The headers used at build time are the local AOSP snapshots under
`AOSP/frameworks/native/libs/nativewindow/include` and
`AOSP/external/mesa3d/include/android_stub`.
