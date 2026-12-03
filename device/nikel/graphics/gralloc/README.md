# nikel gralloc — AIDL allocator V2 + native mapper V5

Runtime-deployed HAL pair for the nikel GSI:

| Component | Path | Interface |
|---|---|---|
| allocator service | `/vendor/bin/hw/android.hardware.graphics.allocator-service.nikel` | `android.hardware.graphics.allocator.IAllocator/default` (AIDL V2) |
| mapper library | `/vendor/lib64/hw/mapper.nikel.so` | IMapper stable-C `AIMAPPER_VERSION_5` |
| VINTF fragments | `/vendor/etc/vintf/manifest/*.xml` | allocator V2 + native mapper 5.0 `nikel` |

Backed by `/dev/dma_heap/system`.  Built with **NDK r27c + CMake** (no Soong).

## Handle contract (`NKL1`)

```
native_handle_t:
  version = sizeof(native_handle_t)
  numFds  = 1
  data[0] = dma-buf fd (from DMA_HEAP_IOCTL_ALLOC)
  numInts = 11
  ints[0]  magic       0x314c4b4e ('NKL1')
  ints[1]  version     1
  ints[2]  width       pixels
  ints[3]  height      pixels
  ints[4]  format      PixelFormat (RGBA_8888=1, RGBX_8888=2)
  ints[5]  stride_px   pixels per row
  ints[6]  usage_lo
  ints[7]  usage_hi
  ints[8]  size        bytes
  ints[9]  id
  ints[10] layer_count (always 1 today)
```

`AllocationResult.stride` is in **pixels**.  This matches the composer
contract in
`handoff/gpu/2026-12-02/composer/GRALLOC-HANDLE-CONTRACT.md` and the Mesa
`u_gralloc_fallback` dmabuf layout (`numFds=1, data[0]=fd`, stride in pixels).

## Allocator

- `allocate2()`: validates RGBA_8888/RGBX_8888, `layerCount==1`,
  `reservedSize==0`, and only the standard `Dataspace` additional option;
  allocates `stride_px = ALIGN(width, 16)` × height × 4 from
  `/dev/dma_heap/system`.
- `isSupported()`: same validation.
- `getIMapperLibrarySuffix()`: returns `"nikel"`.
- `allocate()` (deprecated gralloc4 byte descriptor): returns
  `AllocationError::UNSUPPORTED`; Android 15 libui uses `allocate2()`.

## Mapper (stable-C v5)

Exports `AIMapper_loadIMapper`, `ANDROID_HAL_STABLEC_VERSION` and
`ANDROID_HAL_MAPPER_VERSION`.  Implements:

`importBuffer`, `freeBuffer`, `getTransportSize`, `lock`, `unlock`,
`flushLockedBuffer`, `rereadLockedBuffer`, `getMetadata`,
`getStandardMetadata`, `setMetadata`, `setStandardMetadata`,
`listSupportedMetadataTypes`, `dumpBuffer`, `dumpAllBuffers`,
`getReservedRegion`.

Standard metadata: `BUFFER_ID`, `NAME`, `WIDTH`, `HEIGHT`, `LAYER_COUNT`,
`PIXEL_FORMAT_REQUESTED`, `PIXEL_FORMAT_FOURCC` (ABGR8888 / XBGR8888),
`PIXEL_FORMAT_MODIFIER` (0 = LINEAR), `USAGE`, `ALLOCATION_SIZE`,
`PROTECTED_CONTENT`, `COMPRESSION`, `INTERLACED`, `CHROMA_SITING`,
`PLANE_LAYOUTS` (one plane, RGBA components), `CROP`, `DATASPACE`,
`BLEND_MODE`, `SMPTE2086`, `CTA861_3`, `SMPTE2094_10/40`, `STRIDE`.

`lock()` mmaps the dma-buf with `PROT_READ|PROT_WRITE` (system heap is
cache-coherent; `msync` is best-effort).

The mapper is linked with the NDK static libc++ and depends only on
`libc/libm/libdl/liblog`, so it can be loaded from the isolated `sphal`
linker namespace (which cannot see `libc++_shared.so`).

## Build

```sh
./build-gralloc.sh                 # service + mapper
NIKEL_BUILD_TESTS=1 ./build-gralloc.sh
```

The build uses the VNDK v34 generated AIDL headers/sources (allocator V2,
graphics.common V4, android.hardware.common V2) under `generated/`; they
match the NDK r27c libbinder_ndk ABI and include
`IAllocator::getInterfaceVersion()`.  The NDK's `libbinder_ndk.so` is only a
stub (no `AServiceManager_*`), so the build pulls the real device library for
link time.

Tests intentionally build against the platform libc++ ABI (`std::__1`) by
using the NDK headers with a patched `__config_site` and linking the device's
`libc++.so`; libui's exported `GraphicBufferAllocator::allocate` takes
`std::__1::string`.

## Deploy / run (no reboot)

```sh
./deploy-gralloc.sh          # push to /vendor, touch /apex/apex-info-list.xml,
                             # start the allocator manually (setsid)
adb shell /data/local/tmp/gbuf-test
adb shell 'cd /data/local/tmp && LD_LIBRARY_PATH=/vendor/lib64/egl ./gbuf-egl-test'
```

`/vendor` is tmpfs; a reboot loses the deployment.  The VINTF cache is
reloaded at runtime by touching `/apex/apex-info-list.xml` (servicemanager
re-reads the device manifest on the next `isDeclared`); no reboot is needed.

## Tests

- `gbuf-test`: libui `GraphicBufferAllocator` allocate 1080×1920 RGBA_8888
  (HW_RENDER|HW_TEXTURE|SW_*), mapper V5 import/lock/write/flush/unlock/
  re-lock/verify, standard metadata checks.
- `gbuf-egl-test`: same allocation, then `EGLImage` via
  `EGL_NATIVE_BUFFER_ANDROID`, FBO clear through Panfrost, `glReadPixels` and
  dmabuf content check.

See `handoff/gpu/2026-12-02/gralloc/` for logs and the run status.
