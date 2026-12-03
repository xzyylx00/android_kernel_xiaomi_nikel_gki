# nikel torch-only camera provider

Minimal AIDL camera provider that exposes one back-facing camera with a
flash unit, so Android's `CameraManager`/Quick Settings flashlight tile can
drive `/sys/class/leds/flashlight/brightness`.

- Service: `android.hardware.camera.provider.ICameraProvider/internal/0`
- Device: `device@1.1/internal/0`
- Torch does not open a camera session; `open()` is unsupported.

Build (host-side, no device access):

```sh
./build.sh
```

The resulting vendor tree is written to
`build-gpu/camera-torch/bundle/vendor/`.  The AIDL V1 camera interfaces are
generated from the frozen AOSP API dumps and compiled into the executable
with NDK r27c.  See `handoff/gpu/2026-12-03/camera-torch/README.md` for the
gpu016 boot-ramdisk packaging, artifacts and runtime test plan.

The boot ramdisk has no room for this payload with gzip, so gpu016 uses a
zstd initramfs.  The kernel config has `CONFIG_RD_ZSTD=y`.
