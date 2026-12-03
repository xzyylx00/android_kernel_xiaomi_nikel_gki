# composer3 AIDL HAL — fbdev client-composition presenter (Phase 3)

Host-side build only.  Nothing in this directory has been flashed, installed,
started or tested on the device.

Date: 2026-12-02
Tree: `/home/user/nikel-gki`
Source: `device/nikel/graphics/composer/`
Build bundle: `build-gpu/composer3/bundle/`
Handoff copy: `handoff/gpu/2026-12-02/composer/`

## What it is

A vendor `android.hardware.graphics.composer3` AIDL service derived from the
AOSP goldfish HWC3 skeleton.  It exposes one physical display backed by
`/dev/fb0` and forces **client composition** for every layer:

- SurfaceFlinger (or a test client) composes layers with the GPU/software
  renderer and sends the result as the client target.
- `FbdevFrameComposer` waits for the client-target acquire fence, maps the
  dma-buf, copies rows into the `mmap`ed framebuffer and swaps R/B (fb0 is
  little-endian BGRA; this matches `tests/softui.c`).
- No present fence is returned; `Capability::PRESENT_FENCE_IS_NOT_RELIABLE` is
  advertised.  There is no `/dev/sw_sync` on this kernel.
- A software `VsyncThread` generates 60 Hz vsync callbacks
  (`VSYNC_PERIOD = 16666667 ns`).

Panfrost remains render-only; no KMS/DRM display controller is involved.

## Deliverables

| Path | Purpose |
|---|---|
| `vendor/bin/hw/android.hardware.graphics.composer3-service.nikel` | stripped aarch64 PIE, API 35, static libc++ |
| `vendor/etc/init/android.hardware.graphics.composer3-service.nikel.rc` | init service + `/dev/fb0` ownership |
| `vendor/etc/vintf/manifest/android.hardware.graphics.composer3-service.nikel.xml` | VINTF fragment, composer3 v4 |
| `build-composer.sh` | AIDL generation + NDK r27c/CMake build + bundle |
| `CMakeLists.txt` | build description |
| `src/`, `shim/` | forked/trimmed sources and NDK shims |
| `v4/vendor/` | tested composer3 v4 vendor tree (fallback) |
| `v3/vendor/` | tested composer3 v3 vendor tree (strict 202404 matrix) |
| `GRALLOC-HANDLE-CONTRACT.md` | exact `NKL1` handle layout for the allocator/mapper |
| `boot-ramlog-mmc-gpu007-composer.img` | gpu007 staging image with v4 (handoff copy) |
| `boot-ramlog-mmc-gpu008-v3.img` | gpu008 staging image with v3 (handoff copy) |
| `logs/` | runtime registration/SF/VINTF captures (2026-12-02) |
| `nikel-composer-src.tar.gz` | snapshot of this source directory (handoff copy) |
| `SHA256SUMS` | checksums of the handoff artifacts |
| `build.log` | last clean host build log |

Layouts mirror the vendor root, so the bundle can be copied with
`adb push build-gpu/composer3/bundle/vendor/. /vendor/`.

## Fork / trimming record

Forked from `AOSP/device/generic/goldfish-opengl/system/hwc3/`:

- kept: `Composer`, `ComposerClient`, `Display`, `DisplayConfig`,
  `DisplayFinder`, `Layer`, `VsyncThread`, `FrameComposer`, `FencedBuffer`,
  `Common`, `Device`, `Main`, `Time`.
- removed: `Drm*`, `ClientFrameComposer`, `GuestFrameComposer`,
  `HostFrameComposer`, `NoOpFrameComposer`, `Gralloc`, `HostUtils`,
  `EdidInfo`, `AlternatingImageStorage`, `DrmSwapchain`.
- dependencies removed: libdrm, libui/libgui, minigbm, jsoncpp, libyuv,
  HIDL composer resources, libhidlbase, libutils, libcutils, libbase.
- `ComposerResources` was replaced by a local handle cache: dma-buf fds are
  `dup()`ed and cached per display/layer/slot; slot-only commands reuse the
  cached handle.  This avoids the gralloc mapper dependency.
- `Device` no longer loads a JSON pmem store; persistent boot-config is
  disabled and `BOOT_DISPLAY_CONFIG` is not advertised.

## Build

```sh
cd /home/user/nikel-gki
ANDROID_NDK_HOME=$PWD/build-gpu/android-ndk-r27c \
  ./device/nikel/graphics/composer/build-composer.sh
```

The script:

1. generates NDK AIDL bindings with
   `AOSP/prebuilts/build-tools/linux-x86/bin/aidl --lang=ndk --structured
   --stability=vintf` for:
   - `android.hardware.common` v2
   - `android.hardware.graphics.common` v6
   - `android.hardware.drm.common` v1
   - `android.hardware.graphics.composer3` **v4** (AOSP "current")
2. configures CMake with the NDK r27c toolchain
   (`arm64-v8a`, `android-35`, `c++_static`);
3. links against the VNDK v34 LLNDK stub `libbinder_ndk.so` (the NDK r27c
   stub omits the service-manager symbols);
4. strips and packages the vendor tree.

`BINDER_STABILITY_SUPPORT` is defined so the generated `BnComposer` calls
`AIBinder_markVintfStability()`; the binary references
`AIBinder_markVintfStability@LIBBINDER_NDK30` and
`AServiceManager_addService@LIBBINDER_NDK`.

## Service identity

- init service: `vendor.hwcomposer-3-nikel`
- binary: `/vendor/bin/hw/android.hardware.graphics.composer3-service.nikel`
- binder instance:
  `android.hardware.graphics.composer3.IComposer/default`
- user/group: `system:graphics` (plus `drmrpc`), `SYS_NICE`
- VINTF: `android.hardware.graphics.composer3`, version **4**, interface
  `IComposer`, instance `default`

The rc file runs `chown system graphics /dev/fb0` and `chmod 0660 /dev/fb0`
because simplefb creates the node as `root:root 0600`.  Remove those two
lines if the kernel/uevent rules already assign it to `graphics`.

## Display / buffer contract

`findDisplays()` queries `/dev/fb0` with `FBIOGET_VSCREENINFO` and
`FBIOGET_FSCREENINFO` (1080x1920, stride 4320, 32 bpp on this panel) and
returns one config, id 0, group 0.  If fb0 cannot be queried it falls back to
1080x1920 / 420 dpi / 60 Hz.

The client-target dma-buf geometry is read from the gralloc native handle
using the contract already documented in
`docs/ANDROID-GRAPHICS-PLAN-2026-12-02.md`:

```
numFds = 1, data[0] = dma-buf fd
ints   = [magic='NKL1', version, width, height, PixelFormat,
          stride_px, usage_lo, usage_hi, size, id, layer_count]
```

The composer accepts `RGBA_8888` and `RGBX_8888`.  If the magic does not
match (foreign handle), it falls back to screen-sized RGBA with
`stride = width * 4`.  The fallback can skew if the producer aligns stride;
the Phase-3 allocator/mapper should implement the contract above.

`DMA_BUF_IOCTL_SYNC` is issued around the read when the heap supports it
(ENOTTY/EINVAL is ignored).

## Host-side verification performed

- clean build with NDK r27c + CMake, no compiler warnings/errors;
- binary is aarch64 PIE, API 35, stripped, 493,104 bytes (≈482 KiB);
- SHA-256 `6c3f7761ad9888cde67bc659b9c8d2335f0adba3efe1cf2e2d108b75d1ac8fd0`;
- `NEEDED`: `libbinder_ndk.so`, `liblog.so`, `libm.so`, `libdl.so`, `libc.so`
  only (libc++ is static; nothing else to ship);
- AIDL `IComposer::version == 4` in the generated code;
- `AIBinder_markVintfStability` is called from the generated Bn classes;
- VINTF fragment is a valid `<manifest type="device">` fragment intended for
  `/vendor/etc/vintf/manifest/` (vendor manifest fragments are read by
  `VintfObject` from that directory).

Not performed earlier: install, service start, SurfaceFlinger run, fb0
presentation, VTS.  A runtime registration/start test was later performed on
the connected gpu006 device (see below); no reboot or flash was done.

## Runtime validation — gpu006, 2026-12-02, no reboot

The binary, rc and VINTF fragment were pushed to the writable `/vendor` tmpfs
of the running gpu006 device:

```sh
adb root
adb push build-gpu/composer3/bundle/vendor/. /vendor/
adb shell chmod 0755 /vendor/bin/hw/android.hardware.graphics.composer3-service.nikel
```

`/dev/fb0` was already `system:graphics 0666` on gpu006, so the rc chown was
not needed for this run.

### VINTF cache invalidation (important)

`servicemanager` caches the device VINTF manifest.  Adding a fragment to
`/vendor/etc/vintf/manifest/` does **not** take effect until that cache is
invalidated or servicemanager restarts.  The cache key is the mtime of
`/apex/apex-info-list.xml` (`VintfObject::getDeviceHalManifest()`), so it can
be nudged without a reboot:

```sh
adb shell 'mkdir -p /vendor/etc/vintf/manifest'
adb push ...rc ...xml
adb shell 'touch /apex/apex-info-list.xml'
```

The next servicemanager lookup logs
`getDeviceHalManifest: Reloading VINTF information.` and then
`Found android.hardware.graphics.composer3.IComposer/default in device VINTF
manifest.`  This is the only reboot-free way to make a new VINTF fragment
visible; on a cold boot the fragment is read normally.

### Service registration

Started directly (init does not reload a newly pushed rc without a restart):

```sh
adb shell 'cd /data/local/tmp; nohup /vendor/bin/hw/android.hardware.graphics.composer3-service.nikel >composer3.log 2>&1 &'
```

Verified:

```
service list:
4  android.hardware.graphics.composer3.IComposer/default: [android.hardware.graphics.composer3.IComposer]

ps:
2289 root  android.hardware.graphics.composer3-service.nikel
```

Log:

```
NikelHwc: NikelFbdevHWC (HWComposer3/composer3 v4, /dev/fb0) starting up...
servicemanager: Found android.hardware.graphics.composer3.IComposer/default in device VINTF manifest.
```

### SurfaceFlinger result

SurfaceFlinger was restarted once (`setprop ctl.stop surfaceflinger;
setprop ctl.start surfaceflinger`).  It now gets past EGL **and** past the
HWC lookup:

```
SurfaceFlinger: Using HWComposer service: default
HwcComposer: Loaded AIDL composer3 HAL service
SurfaceFlinger: Connecting display 4619827259835644672(HAL ID 0)
NikelHwc: FbdevOpen: 1080x1920 stride=4320 bpp=32 (...)
NikelHwc: init display:0 with config: id: 0 w:1080 h:1920 ... vsync:59.999999
NikelHwc: onDisplayCreate: display:0
GraphicBufferMapper: gralloc-mapper is missing
libc: Fatal signal 6 (SIGABRT) ... surfaceflinger
DEBUG: Abort message: 'gralloc-mapper is missing'
```

So the composer path was live; at the time of this first capture gralloc was
not yet deployed.  It became available during the v3 test below, which reached
the boot animation.  The v4-capture failure was:

```
servicemanager: Could not find android.hardware.graphics.allocator.IAllocator/default in the VINTF manifest.
GraphicBufferMapper: gralloc-mapper is missing
#03 libui.so (android::GraphicBufferMapper::GraphicBufferMapper()+372)
#08 surfaceflinger (android::SurfaceFlinger::setupNewDisplayDeviceInternal(...))
```

SF aborts in `setupNewDisplayDeviceInternal()` while allocating its internal
framebuffer, before it ever calls `setClientTarget`/`presentDisplay`.  Once
the allocator/mapper agent ships, SF should reach this HAL's present path.

Non-fatal composer errors seen during the same run (SF continued):

```
HwcComposer: getOverlaySupport failed ... EX_SERVICE_SPECIFIC '8'
HwcComposer: getPerFrameMetadataKeys failed ... EX_SERVICE_SPECIFIC '8'
HwcComposer: getMaxLayerPictureProfiles failed ... UNKNOWN_TRANSACTION
```

`getMaxLayerPictureProfiles` is a v4 method whose transaction code in this
AOSP tree's unfrozen "current" v4 does not match the GSI's frozen V4 client;
it is non-fatal (SF uses 0 profiles).  `getOverlaySupport` and
`getPerFrameMetadataKeys` are deliberately `Unsupported`.  Optional later
cleanup: target the released frozen V4 API, or build v3 (see fallback below).

### VINTF result (exact)

`check_vintf` is not installed on this GSI.  `vintf` (the shell/libvintf dump
tool) reports:

```
DM  android.hardware.graphics.composer3.IComposer/default (@4)
FCM android.hardware.graphics.composer3.IComposer/default (@1)
FCM android.hardware.graphics.composer3.IComposer/default (@2)
FCM android.hardware.graphics.composer3.IComposer/default (@3)
```

The device manifest fragment is v4; the framework compatibility matrix
(`compatibility_matrix.202404.xml`, optional) lists only **1–3**.  servicemanager
does not gate `isDeclared` on the FCM, so registration and SF connection work,
but a full VINTF `check_vintf` would not consider v4 declared.  If strict VINTF
compliance is required, use the v3 fallback; it is also the cleanest way to
eliminate the `getMaxLayerPictureProfiles` transaction mismatch.

`ro.sf.lcd_density`: SurfaceFlinger logs
`ro.sf.lcd_density must be defined as a build property` but continues.  It is
a build.prop property, **not** something the composer rc should set.  The
running gpu006 still has it unset; gpu007 already has
`ro.sf.lcd_density=320` in `device/nikel/vendor-ramdisk/build.prop`, so leave
it there.

No HIDL composer 2.1 stub is needed: once the VINTF fragment is visible,
`AidlComposer::isDeclared()` returns true and SF selects the AIDL path
(`Loaded AIDL composer3 HAL service`).  The earlier hwservicemanager message
about `composer@2.1` is only the fallback probe.

After capturing the logs, SurfaceFlinger was stopped again (`ctl.stop
surfaceflinger`) to avoid a restart loop while gralloc is missing; the manually
started composer service was left running and registered.

Runtime captures (raw logcat, filtered composer/SF/allocator lines, dmesg,
service state) are in:

```
handoff/gpu/2026-12-02/composer/logs/
```

### gpu007 staging

The composer binary, rc and VINTF fragment were staged into
`device/nikel/vendor-ramdisk/`:

```
bin/hw/android.hardware.graphics.composer3-service.nikel
etc/init/android.hardware.graphics.composer3-service.nikel.rc
etc/vintf/manifest/android.hardware.graphics.composer3-service.nikel.xml
```

`build.sh` was run (incremental; no flash) and produced a gpu007 staging image
that contains them:

```
out/boot-ramlog-mmc-gpu007.img
0853bdfa5d7979bc4639f08b04b5a5826fa56323f66ece18045b4dac81e8cb84
15773696 bytes
```

The previous density-only gpu007 is preserved as
`out/boot-ramlog-mmc-gpu007-density.img`
(`d342f6349bbf6253b72cfc278e520504c7f10402afcc4c56b3f3f4ba25b396a6`).
A copy of the new image is also in
`handoff/gpu/2026-12-02/composer/boot-ramlog-mmc-gpu007-composer.img`.
The new image also carries the existing gpu006/gpu007 content
(`ro.sf.lcd_density=320`, Mesa EGL bind, Panfrost retry, fb0 perms).

On a cold boot the VINTF fragment is read normally; the `touch
/apex/apex-info-list.xml` trick is only for the currently running boot.

The gpu007 image contains **v4**.  After v3 validated, the vendor-ramdisk
source was switched to the v3 binary and VINTF v3, and a **gpu008** staging
image was built (no flash):

```
out/boot-ramlog-mmc-gpu008.img
37cfae085b9a3f07a2bb35248dae148b26e23933062aac0c7b5ea17c0e14d48c
16502784 bytes
```

The gpu008 ramdisk contains the v3 binary
(`b1c9248c...`) and `<version>3</version>`.  Both gpu007 (v4) and gpu008 (v3)
are kept; gpu008 is the recommended next test image.

## v3 variant (strict GSI-matrix compliance) — built and tested

Built against the frozen composer3 v3 API:

```sh
COMPOSER_API=v3 ./device/nikel/graphics/composer/build-composer.sh
# output: build-gpu/composer3-v3/bundle/
```

The v3 bundle has `IComposer::version = 3` and VINTF
`<version>3</version>`, and the v4-only client methods are compiled out with
`NIKEL_COMPOSER_AIDL_V3`.

Run-time test (no reboot/flash) replaced the v4 process, pushed the v3 binary
and fragment, nudged the servicemanager VINTF cache, started the service, and
restarted SurfaceFlinger once.  The gralloc allocator/mapper had also become
available, so SF went all the way through client composition:

```
HwcComposer: Loaded AIDL composer3 HAL service
SurfaceFlinger: Connecting display 4619827259835644672(HAL ID 0)
SurfaceFlinger: Enter boot animation
NikelHwc: presentClientTarget: presented frame 1 (1080x1920 from 1080x1920, stride 4352/4320)
NikelHwc: presentClientTarget: presented frame 300 ...
... frame 2400 ...
```

The boot animation is visibly correct (1080x1920 black background with the
three white LineageOS circles); a screencap is saved as
`logs/v3-sf-bootanim.png`.  `init.svc.bootanim=running`, SF is stable, and
there is no `gralloc-mapper is missing`.

SF was later stopped by an external `setprop ctl.stop surfaceflinger`
(pid 10901, 08:42:23), not by this test; the captures above are from the
running interval.  The composer service remained alive.

`vintf` now shows a strict match:

```
DM  FCM  android.hardware.graphics.composer3.IComposer/default (@3)
     FCM  android.hardware.graphics.composer3.IComposer/default (@1)
     FCM  android.hardware.graphics.composer3.IComposer/default (@2)
     FCM  android.hardware.graphics.composer3.IComposer/default (@3)
```

The v3 binary is 478,208 bytes, SHA-256
`b1c9248c74974672944fd3b72e6d267e357ba5fcb61332f82ba391e6b04f7e76`.

`getMaxLayerPictureProfiles` still logs `UNKNOWN_TRANSACTION` because SF's V4
client calls that v4 method even when the service negotiates v3.  It is
non-fatal (SF continues and the boot animation runs).  The v4 service answered
it with `Unsupported` instead; that is the only observable v4 advantage.

**Recommendation: bake v3 into gpu008.**  It is the strictly GSI-matrix
compatible variant and it presents frames correctly.  Keep v4 in `v4/` as a
fallback if a future GSI/client requires v4 behavior.

## Next-boot test plan (gpu007)

The staged gpu007 image contains the rc, so after a reboot the normal init
path applies.  On the currently running gpu006 boot, use the runtime section
above instead: init does not reload a newly pushed rc, and servicemanager
needs the `apex-info-list.xml` mtime nudge to see a new VINTF fragment.

```sh
# from the host
adb root
adb push build-gpu/composer3/bundle/vendor/. /vendor/
adb shell chmod 0755 /vendor/bin/hw/android.hardware.graphics.composer3-service.nikel
adb shell setprop ctl.start vendor.hwcomposer-3-nikel
# alternative on builds with the init `start` helper:
# adb shell start vendor.hwcomposer-3-nikel

# service registered?
adb shell service list | grep android.hardware.graphics.composer3
adb shell lshal 2>/dev/null | grep composer3

# logs
adb logcat -s NikelHwc
```

Expected log lines:

```
NikelHwc: FbdevOpen: 1080x1920 stride=4320 bpp=32 (...)
NikelHwc: FbdevFrameComposer::init: opening /dev/fb0 for client-composition presentation
NikelHwc: NikelFbdevHWC (HWComposer3/composer3 v4, /dev/fb0) starting up...
NikelHwc: onDisplayCreate: display:0
```

SurfaceFlinger logs the hotplug side itself:

```
HwcComposer: Loaded AIDL composer3 HAL service
SurfaceFlinger: Connecting display 4619827259835644672(HAL ID 0)
```

Once SurfaceFlinger reaches the composer (after EGL and gralloc exist), the
first presented frame logs:

```
NikelHwc: presentClientTarget: presented frame 1 (1080x1920 from 1080x1920, stride 4320/4320)
```

A quick visual check can be made with the existing software UI path
(`tests/softui.c`) before SurfaceFlinger is ready; that path does not use this
HAL.

## Remaining blockers / caveats

1. **Resolved: gralloc and boot animation.**  With the allocator/mapper
   present and the v3 composer, SurfaceFlinger reaches
   `Enter boot animation`, the composer presents frames 1..2400 with the real
   gralloc stride (`4352` bytes), and the LineageOS boot animation is visibly
   correct (`logs/v3-sf-bootanim.png`).  Remaining work is the rest of the
   Android boot (system_server/launcher) on this stack, not the composer.
2. **No present fence** (`/dev/sw_sync` absent).  The service advertises
   `PRESENT_FENCE_IS_NOT_RELIABLE` and performs a synchronous copy, so layer
   buffers are reusable when `presentDisplay` returns.
3. **VINTF**: the v3 variant is a strict `DM FCM @3` match for the 202404
   matrix.  The v4 variant is kept as a fallback but is outside the matrix
   (FCM lists 1–3).  With v3, SF's V4 client still calls
   `getMaxLayerPictureProfiles` and logs `UNKNOWN_TRANSACTION`; it is
   non-fatal and does not affect presentation.
4. **Client-target handle contract validated.**  The gralloc allocator/mapper
   produced a 1088-pixel (4352-byte) stride and the composer read it correctly
   via the `NKL1` handle (`presented frame ... stride 4352/4320`).  See
   `GRALLOC-HANDLE-CONTRACT.md`.
5. **Layer buffer slots are never cleared** (`LayerCommand.bufferSlotsToClear`
   is ignored).  With client composition the layer buffers are not read, and
   the cache is bounded by layers × slots, so this is only a small fd leak.
6. **SELinux**: the device currently boots permissive; no policy is shipped
   here.  A permissive/`init`-domain HAL is assumed.
7. **Panfrost probe retry** (first-boot `-22` from the plan) is still a kernel
   userspace-integration dependency; it is not addressed here.
8. The EDID is the goldfish 128-byte EDID (display name `EMU_display_0`);
   SurfaceFlinger accepts it.  It can be replaced with a panel-specific EDID
   later.
9. **Boot image headroom**: gpu008 is 16,502,784 bytes, under the 16 MiB
   limit but only ~274 KiB of headroom.  Future ramdisk additions need care.

## composer3 v3 variant (built and tested)

Only three `IComposerClient` methods are v4-only:
`getMaxLayerPictureProfiles`, `startHdcpNegotiation`, `getLuts` (plus the LUT
and display-config v4 types).  The source guards them with
`#ifndef NIKEL_COMPOSER_AIDL_V3`, and the build script selects the frozen API:

```sh
COMPOSER_API=v3 ./device/nikel/graphics/composer/build-composer.sh
# output: build-gpu/composer3-v3/bundle/
```

`build-composer.sh` then:

1. generates from
   `AOSP/hardware/interfaces/graphics/composer/aidl/aidl_api/android.hardware.graphics.composer3/3`;
2. passes `-DNIKEL_COMPOSER_AIDL_V3=ON`;
3. writes a VINTF fragment with `<version>3</version>`.

The v3 binary and vendor tree are included in `v3/`.  The v4 variant remains
in `v4/` for fallback.  gpu008 contains v3; gpu007 contains v4.
