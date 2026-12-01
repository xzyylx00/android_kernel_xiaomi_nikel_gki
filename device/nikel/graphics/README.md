# Panfrost / Mesa userspace (Phase 2)

The kernel side is the mainline Panfrost driver plus the MT6797 MFG power,
clock and VGPU glue.  This directory builds the userspace needed for an
offscreen GLES test through Mesa's Panfrost Gallium driver.

It is **not** the Android EGL/gralloc/HWC stack.  Phase 3 will add that.

## Build

Requirements:

- Android NDK r27 (or newer) for `aarch64-linux-android35`
- `meson`, `ninja`, `pkg-config`, `bison`, `flex`, Python `mako`/`pyyaml`
- Mesa 24.3.4, libdrm 2.4.124 and zlib 1.3.1 sources

Set:

```sh
export ANDROID_NDK_HOME=$HOME/nikel-gki/build-gpu/android-ndk-r27c
./device/nikel/graphics/build-mesa.sh
```

The script builds `libdrm`, `zlib`, Mesa's Panfrost Gallium driver and
`gpu-gles` into `build-gpu/bundle/`.  It is deliberately a host-side build;
nothing is committed except sources and this script.

## Software renderer (no GPU, no frameworks/base)

`build-swrast.sh` builds Mesa's pure-software **softpipe** GLES2 stack with the
same NDK and sources, then packages it in `build-gpu/swrast-bundle/`.  It needs
no `frameworks/base` and no AOSP build.  It is independent of the Panfrost
bundle and is useful while the Mali GPU is still being brought up.

```sh
export ANDROID_NDK_HOME=$HOME/nikel-gki/build-gpu/android-ndk-r27c
./device/nikel/graphics/build-swrast.sh
adb push build-gpu/swrast-bundle/. /data/local/tmp/swrast/
adb shell 'cd /data/local/tmp/swrast && \
  LD_LIBRARY_PATH=$PWD/lib64/egl EGL_PLATFORM=surfaceless \
  LIBGL_ALWAYS_SOFTWARE=1 ./bin/gles-offscreen --size 64'
```

Verified on the nikel GSI (Android 15).  Output:

```
renderer=softpipe
version=OpenGL ES 3.1 Mesa 24.3.4
vendor=Mesa
mid=0,255,0,255 corner=0,0,255,255
PASS 64x64
```

`gles-offscreen` draws a green triangle over a blue clear into a surfaceless
pbuffer, reads it back, and checks the centre/corner pixels.  It does not
require the Mali renderer or a thermal zone, unlike `gpu-gles`.

## Interactive software UI (`softui`)

`tests/softui.c` is a fuller software-rendered UI on `/dev/fb0`: a 5×7
texture-atlas font (`tests/font5x7.h`), a launcher-style home screen with a
live clock and app grid, an app screen with animated toggles, crossfade
transitions, tap ripples, and touch input from the MT touchscreen.  It has no
dependency on SurfaceFlinger or `frameworks/base`.

```sh
adb shell 'cd /data/local/tmp/swrast && \
  LD_LIBRARY_PATH=$PWD/lib64/egl EGL_PLATFORM=surfaceless \
  LIBGL_ALWAYS_SOFTWARE=1 ./bin/softui --scale 2 --fps 20'
```

`--scale N` renders at 1/N resolution and upscales in the blit (2 = 540×960
internal).  Touch works with real taps; taps open an app, rows toggle, BACK
returns.  Note: on this kernel the CPU clusters run at ~180–600 MHz because
mainline has no MT6797 CPU DVFS, so it is slow; see
`handoff/docs/DVFS-PORT-2026-12-01.md`.

## Device test storage

Use the unused `cust` partition (`/dev/block/mmcblk0p26`, ~518 MB) for the
bundle.  `install-cust.sh` is intended to run from TWRP:

```sh
adb push build-gpu/bundle /tmp/gpu-bundle
adb shell sh /tmp/install-cust.sh
```

Then, as root on Android:

```sh
export LD_LIBRARY_PATH=/mnt/cust/gpu/lib64/egl
/mnt/cust/gpu/bin/gpu-gles --zone /dev/null --frames 20
```

Expected: `Mali-T880 (Panfrost)`, Mesa 24.3.4, 20 correct frames.

## Why not the boot ramdisk

The boot image is already 15.6 MB against a 16 MB limit.  The Mesa bundle is
about 20 MB, so it cannot live in the ramdisk.  The `cust` partition keeps
the GSI and GKI images unchanged.
