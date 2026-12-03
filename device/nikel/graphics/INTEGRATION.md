# Android graphics integration notes (nikel)

Status: kernel Panfrost + Mesa Android vendor EGL are working.  SurfaceFlinger
still needs gralloc and composer.

## Vendor EGL layout

- The boot ramdisk is full, so the Mesa Android bundle lives on `cust`
  (`/dev/block/mmcblk0p26`, ext4) at `/mnt/cust/gpu`.
- `init.mt6797.rc` (`on late-init`) mounts p26 read-only and bind-mounts
  `/mnt/cust/gpu/lib64/egl` over `/vendor/lib64/egl`.
- `device/nikel/vendor-ramdisk/build.prop` sets `ro.hardware.egl=mt6797`.
- Install with `device/nikel/graphics/install-mesa-android-cust.sh`; it refuses
  to format p26 and leaves it read-only afterwards.

## dmabuf / gralloc handle contract

The Mesa `u_gralloc_fallback` consumes a single-plane dmabuf as:

```
native_handle_t:
    version = sizeof(native_handle_t)
    numFds  = 1
    numInts = 0
    data[0] = dmabuf fd

ANativeWindowBuffer:
    width, height
    stride = stride in pixels
    format = HAL_PIXEL_FORMAT_RGBA_8888 (1)
    usage  = 0
```

`EGL_ANDROID_image_native_buffer` + `eglCreateImageKHR` was tested with a
linear `/dev/dma_heap/system` buffer (64x64 RGBA) and passed: FBO clear/readback
and the dmabuf mapping both showed green.  The fallback reports
`DRM_FORMAT_MOD_INVALID`, which Panfrost accepted; if a future allocation is
rejected, set `DRM_FORMAT_MOD_LINEAR` in `u_gralloc_fallback.c` for linear
buffers.

## VINTF

EGL/GLES is selected by `ro.hardware.egl`; it is not a VINTF HAL service, so no
manifest entry is required for the Mesa bundle.

The gralloc allocator/mapper and composer3 HALs **do** need vendor VINTF
entries (and service binaries) when they are ready:

```
android.hardware.graphics.allocator        (AIDL V2 / mapper 4.x)
android.hardware.graphics.composer3       (AIDL)
```

Do not declare them in the vendor manifest until their services exist,
otherwise VINTF checks will fail at boot.

## SELinux

The current bring-up boots permissive (`androidboot.selinux=permissive`).
A production enforcing policy must label the cust bind mount as
`vendor_file` (and grant the graphics domains execute/read access), or the
EGL loader will be denied.

## Tests

- Build: `device/nikel/graphics/build-mesa-android.sh`
- Display: `build-gpu/mesa-android-bundle/bin/egl-display-test`
  (standalone with `LD_LIBRARY_PATH`, and through the system loader with the
  cust bind mount + `persist.graphics.egl=mt6797`).
- dmabuf import: `build-gpu/mesa-android-bundle/bin/dmabuf-egl-test`
  (currently source at `device/nikel/graphics/tests/dmabuf-egl-test.cpp`).
