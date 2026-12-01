# SwiftShader arm64 build — 2026-12-01

Status: **built and loadable; GSI integration incomplete.**

## What was built

`libvk_swiftshader.so` for **arm64 Android 35** with the NDK r27c toolchain,
including SwiftShader's vendored LLVM-10 JIT. Output:

- `build-gpu/swiftshader-build/libvk_swiftshader.so` (~50 MB, stripped ~49 MB)
- `build-gpu/swiftshader-bundle/` : `libvk_swiftshader.so`,
  `libvulkan.so` (drop-in), `vk_swiftshader_icd.json`

This is the fast software **Vulkan** implementation (JIT), intended to replace
Mesa softpipe (TGSI interpreter) for both the standalone UI and a
software-rendered SurfaceFlinger.

## Why standalone CMake, not Soong

The partial Android-16 AOSP tree cannot run a full Soong build here. SwiftShader
ships a CMake build with vendored LLVM, so it can be built with just the NDK.
`cmake` was installed into user space with `pip install --user cmake` (no sudo).

## Build recipe

See `device/nikel/graphics/build-swiftshader.sh`. It:
1. copies AOSP Android headers the NDK lacks:
   - `frameworks/native/vulkan/include/vulkan/vk_android_native_buffer.h`
   - AOSP `hardware/libhardware/include/hardware/hardware.h`
   - `frameworks/native/vulkan/include/hardware/hwvulkan.h`
   - `frameworks/native/libs/nativewindow/include/vndk/hardware_buffer.h`
   - SwiftShader's own `include/Android/{cutils,android,...}` stubs
2. applies the patches in `device/nikel/graphics/swiftshader-patches/`
   (CMake Android branches, `VkGetProcAddress`/`VkImage` include guards,
   external-memory compile-out);
3. generates `src/Vulkan/commit.h` with `src/commit_id.py`;
4. configures with the NDK toolchain and builds `vk_swiftshader`.

CMake 4 needed `-DCMAKE_POLICY_VERSION_MINIMUM=3.5` (marl).

## Integration result / remaining blocker

- ANGLE (GSI `libEGL_angle.so`) loads and reaches Vulkan.
- With the **system** `libvulkan.so`, instance creation succeeds but
  `vkEnumeratePhysicalDevices` returns **0** (`vk_renderer.cpp:2269`).
- Android's `libvulkan.so` is **not** the Khronos ICD loader: it loads a vendor
  **HAL module** via `hw_get_module`/`GraphicsEnv::getDriverPath()` based on
  `ro.hardware.vulkan` / `ro.board.platform`, expecting `vulkan.<name>.so`
  with Android `hwvulkan` module info. A bare SwiftShader `libvulkan.so`
  dropped in `/vendor/lib64/hw/` is not accepted.
- `dlopen` of SwiftShader works; loading two copies triggers a vendored-LLVM
  "option registered more than once" abort, so exactly one copy may be loaded
  per process.

## Next options

1. **Vulkan HAL wrapper**: small `vulkan.<name>.so` that exports
   `HAL_MODULE_INFO_SYM` and forwards `vkGetInstanceProcAddr`/device calls to
   SwiftShader's `libvulkan.so`. Then Android's loader accepts it. This is the
   least invasive path and fits the `cust`-as-vendor overlay.
2. **Build ANGLE with `ANGLE_USE_CUSTOM_LIBVULKAN`** so ANGLE loads
   `libvulkan.so` from its module dir (our SwiftShader drop-in), bypassing the
   Android HAL loader. Larger (ANGLE build).
3. Keep using softpipe for GLES and accept its speed.

## Device notes

- SELinux is already **Permissive**.
- `/vendor` is writable tmpfs (vendor ramdisk); writing the driver there is
  volatile. A persistent copy belongs on `cust` with the vendor overlay.
- The DL/ICD experiments wrote only to `/vendor` tmpfs and set
  `ro.hardware.vulkan`; both revert on reboot, and the GSI image is untouched.
