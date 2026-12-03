#!/bin/sh
# Build Mesa 24.3.4 as an Android vendor EGL/GLES stack for nikel.
#
# Output: build-gpu/mesa-android-bundle/
#   lib64/egl/libEGL_mt6797.so
#   lib64/egl/libGLESv1_CM_mt6797.so
#   lib64/egl/libGLESv2_mt6797.so
#   lib64/egl/libgallium-24.3.4.so, libglapi.so.0, libdrm.so.2,
#   lib64/egl/libexpat.so.1, libz.so.1, libc++_shared.so
#   bin/egl-display-test
#
# This is a host-side cross build; it reuses the Mesa source tree and the
# libdrm/zlib/expat prefix produced by build-mesa.sh.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
BUILD=${BUILD:-"$ROOT/build-gpu"}
NDK=${ANDROID_NDK_HOME:-"$BUILD/android-ndk-r27c"}
CROSS="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang"
CROSSXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang++"
READELF="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
MESAB="$BUILD/mesa-build"
SRC="$BUILD/mesa-src"
DEPS="$MESAB/prefix"
PREFIX="$MESAB/prefix-android"
BDIR="$MESAB/build-mesa-android"
OUT="$BUILD/mesa-android-bundle"
DEST="$OUT/lib64/egl"
SHIM="$ROOT/device/nikel/graphics/mesa-android-shim"
AOSP="$ROOT/AOSP"
AOSP_NW="$AOSP/frameworks/native/libs/nativewindow/include"
AOSP_NB="$AOSP/frameworks/native/libs/nativebase/include"
AOSP_STUB="$AOSP/external/mesa3d/include/android_stub"

[ -x "$CROSS" ] || { echo "missing $CROSS" >&2; exit 1; }
[ -d "$MESAB/mesa-24.3.4" ] || {
	echo "missing $MESAB/mesa-24.3.4 (run build-mesa.sh once)" >&2; exit 1; }
[ -d "$DEPS/lib/pkgconfig" ] || {
	echo "missing $DEPS (run build-mesa.sh once)" >&2; exit 1; }
[ -f "$AOSP_STUB/system/graphics.h" ] || {
	echo "missing AOSP android_stub headers" >&2; exit 1; }
[ -f "$SHIM/nativewindow_stub.cpp" ] || {
	echo "missing $SHIM" >&2; exit 1; }

# Android platform sources need the AOSP nativewindow/system headers and the
# Mesa android_stub headers.  Keep the AOSP nativewindow copy first so its
# system/window.h wins over the older stub.
INC="-I$AOSP_NW -I$AOSP_NB -I$AOSP_STUB -I$SHIM"

# Use our cutils/hardware/nativewindow shims instead of Mesa's minimal stubs.
cp -f "$SHIM/cutils_stub.cpp" "$MESAB/mesa-24.3.4/src/android_stub/cutils_stub.cpp"
cp -f "$SHIM/hardware_stub.cpp" "$MESAB/mesa-24.3.4/src/android_stub/hardware_stub.cpp"
cp -f "$SHIM/nativewindow_stub.cpp" "$MESAB/mesa-24.3.4/src/android_stub/nativewindow_stub.cpp"
# Mesa's bundled android_stub headers predate ANativeWindowQuery and the
# modern ANativeWindow struct.  Use the AOSP snapshot for these two files.
cp -f "$AOSP_NW/system/window.h" \
	"$MESAB/mesa-24.3.4/include/android_stub/system/window.h"
cp -f "$AOSP_NW/android/native_window.h" \
	"$MESAB/mesa-24.3.4/include/android_stub/android/native_window.h"
mkdir -p "$MESAB/mesa-24.3.4/include/android_stub/apex"
cp -f "$AOSP_NW/vndk/hardware_buffer.h" \
	"$MESAB/mesa-24.3.4/include/android_stub/vndk/hardware_buffer.h"
cp -f "$AOSP_NW/apex/window.h" \
	"$MESAB/mesa-24.3.4/include/android_stub/apex/window.h"
for h in data_space.h hardware_buffer.h hdr_metadata.h rect.h; do
	[ -f "$AOSP_NW/android/$h" ] && \
		cp -f "$AOSP_NW/android/$h" \
			"$MESAB/mesa-24.3.4/include/android_stub/android/$h"
done
# Link the android stub libraries into libEGL statically; --exclude-libs
# below keeps their symbols from interposing on the system's libs.
sed -i 's/shared_library(/static_library(/' \
	"$MESAB/mesa-24.3.4/src/android_stub/meson.build"

cd "$MESAB"
rm -rf "$BDIR" "$PREFIX" "$OUT"
mkdir -p "$DEST" "$OUT/bin"

cat > cross-android-egl.txt <<CROSSEOF
[binaries]
c = '$CROSS'
cpp = '$CROSSXX'
ar = '${NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-ar'
strip = '${NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'android'
cpu_family = 'aarch64'
cpu = 'aarch64'
endian = 'little'
[properties]
needs_exe_wrapper = false
CROSSEOF

export PKG_CONFIG_LIBDIR="$DEPS/lib/pkgconfig"
export PKG_CONFIG_PATH=
meson setup "$BDIR" mesa-24.3.4 --cross-file cross-android-egl.txt \
	--prefix="$PREFIX" --libdir=lib --buildtype=release \
	-Dc_args="$INC" -Dcpp_args="$INC" \
	-Dplatforms=android -Dplatform-sdk-version=35 \
	-Dgallium-drivers=panfrost -Dvulkan-drivers= -Dgbm=disabled \
	-Dglx=disabled -Degl=enabled -Dgles1=enabled -Dgles2=enabled \
	-Dopengl=true -Dglvnd=disabled -Dllvm=disabled -Dshared-glapi=enabled \
	-Dzstd=disabled -Dxmlconfig=disabled -Dvalgrind=disabled \
	-Dlibunwind=disabled -Dgallium-vdpau=disabled -Dgallium-va=disabled \
	-Dgallium-xa=disabled -Dgallium-nine=false -Dgallium-opencl=disabled \
	-Dbuild-tests=false -Dandroid-stub=true \
	-Dandroid-libbacktrace=disabled -Dandroid-strict=false
ninja -C "$BDIR" -j"${JOBS:-2}" install

# Collect the Android vendor EGL/GLES stack.
cp -L "$PREFIX/lib/libEGL.so" "$DEST/libEGL_mt6797.so"
cp -L "$PREFIX/lib/libGLESv1_CM.so" "$DEST/libGLESv1_CM_mt6797.so"
cp -L "$PREFIX/lib/libGLESv2.so" "$DEST/libGLESv2_mt6797.so"
cp -L "$PREFIX/lib/libgallium_dri.so" "$DEST/libgallium-24.3.4.so"
cp -L "$PREFIX/lib/libglapi.so" "$DEST/libglapi.so.0"
cp -L "$DEPS/lib/libdrm.so" "$DEST/libdrm.so"
cp -L "$DEPS/lib/libexpat.so.1" "$DEST/" 2>/dev/null || true
cp -L "$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/35/libz.so" \
	"$DEST/libz.so" 2>/dev/null || true
cp -L "$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" \
	"$DEST/libc++_shared.so"

ln -sf libEGL_mt6797.so "$DEST/libEGL.so.1"
ln -sf libEGL.so.1 "$DEST/libEGL.so"
ln -sf libGLESv1_CM_mt6797.so "$DEST/libGLESv1_CM.so.1"
ln -sf libGLESv1_CM_mt6797.so "$DEST/libGLESv1_CM.so"
ln -sf libGLESv2_mt6797.so "$DEST/libGLESv2.so.2"
ln -sf libGLESv2_mt6797.so "$DEST/libGLESv2.so"
ln -sf libgallium-24.3.4.so "$DEST/libgallium_dri.so"
ln -sf libglapi.so.0 "$DEST/libglapi.so"
ln -sf libdrm.so "$DEST/libdrm.so.2"
ln -sf libexpat.so.1 "$DEST/libexpat.so.1" 2>/dev/null || true
ln -sf libz.so "$DEST/libz.so.1" 2>/dev/null || true

"$CROSS" -O2 -I"$PREFIX/include" -I"$AOSP_NW" -I"$AOSP_STUB" \
	-o "$OUT/bin/egl-display-test" \
	"$ROOT/device/nikel/graphics/tests/egl-display-test.c" \
	-L"$DEST" -lEGL -lGLESv2 -lm

echo "built $OUT"
"$READELF" -d "$DEST/libEGL_mt6797.so" | grep NEEDED || true
ls -lh "$DEST" "$OUT/bin"
