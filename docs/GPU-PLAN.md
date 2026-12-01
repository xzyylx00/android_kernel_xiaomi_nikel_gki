# GPU plan / why hardware GLES cannot be finished on this host

Status: **not feasible in this environment.**  This note records the
evidence so the decision does not have to be re-investigated.

## Goal and constraints

- Run the stock LineageOS 22.2 arm64 GSI (Android 15, API 35) on nikel
  (MT6797, Mali-T880 MP4).
- Keep the GSI byte-identical (p27 read-only) and the GKI 6.6 kernel
  KMI-compatible (board code as DT + loadable modules in the boot ramdisk).
- No vendor partition; vendor userspace lives in `/vendor` on the ramdisk.
- No large downloads (traffic-limited), ~5.7 GB free on `/home`.

## What the GPU needs

Android graphics is a three-layer stack; all three must match:

1. **Kernel driver** — Arm Mali `kbase` (proprietary, out-of-tree) or
   mainline Panfrost, plus MT6797 power domains, GPU clocks and IOMMU.
2. **Userspace GL/EGL/Vulkan** — for Mali this is Arm's prebuilt
   `libGLES_mali.so` / `libEGL_mali.so` / Vulkan blob; for Panfrost it is
   Mesa's Panfrost Gallium + Android EGL/GLES.
3. **Buffer/presentation HALs** — a gralloc (mapper) implementation and a
   composer HAL (AIDL composer3 on Android 15), which SurfaceFlinger
   binds to at startup.

## What exists here

| Piece | State |
|---|---|
| MT6797 GPU DT node | present (`mali@13040000`, MFG clocks, JOB/MMU/GPU IRQs) |
| Mali **kbase** source (3.18 vendor tree) | present, **147 files / ~39k LOC** (`drivers/gpu/arm/mali`) |
| MTK GPU platform glue (3.18 vendor tree) | present, **1044 files / ~249k LOC** (`drivers/misc/mediatek/gpu`, DVFS/EMI/power) |
| GKI 6.6 Panfrost driver source | present, but **not enabled** in `nikel_defconfig` |
| GKI 6.6 MT6797 GPU power domain (`mtk-scpsys`) | **absent** (tree has no `mtk-scpsys.c`; no MT6797 support) |
| GKI 6.6 MT6797 IOMMU (`mtk_iommu`) | **absent** (supports mt2712/6779/6795/8167/8173/8183/8186/8188) |
| GSI `libGLES_mali` / `libEGL_mali` | **absent** |
| GSI SwiftShader / Vulkan ICD | **absent** (`libvulkan.so` loader only; emulator `vulkan.ranchu.so` is virtio-gpu) |
| GSI GLES | ANGLE only (`libEGL_angle.so`, `libGLESv2_angle.so`), which needs a Vulkan ICD → none |
| Userspace Mali blobs anywhere on this host | **none** (no stock ROM image either) |
| Free disk | **5.7 GB** |

SurfaceFlinger currently dies exactly here:
`libEGL: couldn't find an OpenGL ES implementation`, after which
system_server blocks in `StartDisplayManager`.

## Why "write a GPU driver" cannot complete the job

- **A kernel driver alone produces no GLES.**  Android's EGL loader needs a
  vendor EGL/GLES implementation.  The GSI has none, and the only matching
  userspace (Arm's Mali blob) is proprietary, not on disk, and tied to the
  exact kbase ioctl/ABI version and to Android 6/7-era gralloc.
- **Porting the vendor kbase is possible in principle but useless here.**
  The 3.18 kbase (~39k LOC) would have to be ported to 6.6 (dma-buf,
  shrinker, mmap, PM and fence APIs) together with the MTK power/DVFS and
  IOMMU glue (the full glue is ~249k LOC; the necessary subset is still
  large), plus MT6797 MFG MTCMOS control, because GKI 6.6 has no MT6797
  scpsys or IOMMU support.  Even a perfect module cannot be used without
  the Arm userspace blob, which is not available.
- **The blob would still not fit the GSI.**  Android 15 expects gralloc
  4/5 (AHardwareBuffer, mapper AIDL/HIDL) and composer3 AIDL.  The stock
  Android 6/7 Mali blobs and MTK gralloc/composer implement the old
  gralloc0/HIDL 2.x model; they would need porting on top of the blob.
- **Panfrost alternative is blocked at userspace.**  Panfrost in 6.6 can
  drive T880, but MT6797 scpsys/IOMMU support is missing (power/clock could
  be hacked in a module), and Android still needs a Panfrost-based
  Mesa EGL/GLES stack plus gralloc and composer.  Building Mesa for
  Android needs the NDK (~0.7 GB), build tools and several GB of source
  and object files; the host has 5.7 GB free, which is not enough with the
  NDK installed, and the download budget is exceeded.

## The only realistic route to a UI

Software rendering, not a GPU driver:

- SwiftShader (software Vulkan ICD) + a small composer/gralloc HAL that
  presents the composed buffer to `/dev/fb0` (our simplefb/RDMA path).
- Cost: **~4.5–5 GB download and ~15–20 GB build space**, per
  `DOWNLOADS.md`.  The host has 5.7 GB free, so this needs a larger disk
  and an explicitly allowed download window.

## Update 2026-12-01: software GLES verified offscreen

A standalone Mesa **softpipe** build now runs on the GSI and renders correct
GLES3 pixels offscreen, with no Mali GPU and no `frameworks/base`.  Built with
the NDK from the Mesa sources already on disk:

```
renderer=softpipe
version=OpenGL ES 3.1 Mesa 24.3.4
mid=0,255,0,255 corner=0,0,255,255
PASS 64x64
```

See `device/nikel/graphics/build-swrast.sh` and
`device/nikel/graphics/tests/gles-offscreen.c`.  This proves the userspace
software GL path; it is **not** yet a UI.  SurfaceFlinger still needs a
gralloc mapper and composer3 HAL that present the composed buffer, so the
"only realistic route to a UI" paragraph above still applies to on-screen
output.  A separate Vulkan stack (SwiftShader) is not required just to get
GLES; softpipe covers GLES2/GLES3 for offscreen and can back a future
software composer.

## Suggested groundwork (only if wanted)

Kernel-only experiments that stay GKI/GSI compatible but have **no UI
benefit** until userspace exists:

- enable `CONFIG_DRM_PANFROST=m` (Panfrost is already in 6.6), add a
  `panfrost` DT node for `arm,mali-t880` with the MFG clocks, and implement
  the MFG MTCMOS enable sequence as a small module (no scpsys);
- port enough of the vendor kbase to load as a module and report a DRM
  device (still unusable without the Arm blob).

Neither is recommended as a deliverable on its own.
