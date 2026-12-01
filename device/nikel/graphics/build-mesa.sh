#!/bin/sh
# Build Mesa's Panfrost GLES stack for Android aarch64 and the offscreen
# gpu-gles test.  Host-side only; binaries stay under build-gpu/.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
BUILD=${BUILD:-"$ROOT/build-gpu"}
NDK=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to NDK r27+}
CROSS="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang"
CROSSXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang++"
PREFIX="$BUILD/mesa-build/prefix"
SRC="$BUILD/mesa-src"
MESAB="$BUILD/mesa-build"

[ -x "$CROSS" ] || { echo "missing $CROSS" >&2; exit 1; }
[ -f "$SRC/mesa-24.3.4.tar.xz" ] || {
	echo "missing Mesa source in $SRC (mesa-24.3.4.tar.xz)" >&2; exit 1; }
[ -f "$SRC/libdrm-2.4.124.tar.xz" ] || {
	echo "missing libdrm source in $SRC" >&2; exit 1; }
[ -f "$SRC/zlib-1.3.1.tar.gz" ] || {
	echo "missing zlib source in $SRC" >&2; exit 1; }

mkdir -p "$MESAB" "$BUILD/bundle/lib64/egl" "$BUILD/bundle/bin"
cd "$MESAB"
[ -d zlib-1.3.1 ] || tar xf "$SRC/zlib-1.3.1.tar.gz"
[ -d libdrm-2.4.124 ] || tar xf "$SRC/libdrm-2.4.124.tar.xz"
[ -d mesa-24.3.4 ] || tar xf "$SRC/mesa-24.3.4.tar.xz"

cat > cross-android.txt <<CROSSEOF
[binaries]
c = '$CROSS'
cpp = '$CROSSXX'
ar = '${NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-ar'
strip = '${NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip'
pkg-config = 'pkg-config'
[host_machine]
system = 'linux'
cpu_family = 'aarch64'
cpu = 'aarch64'
endian = 'little'
[properties]
needs_exe_wrapper = false
CROSSEOF

mkdir -p stub/cutils
printf '%s\n' \
	'#pragma once' \
	'#define ATRACE_TAG_GRAPHICS 0' \
	'static inline void atrace_begin(int t, const char *n){(void)t;(void)n;}' \
	'static inline void atrace_end(int t){(void)t;}' > stub/cutils/trace.h

( cd zlib-1.3.1 && CHOST=aarch64-linux-android CC="$CROSS" \
	./configure --static --prefix="$PREFIX" >/dev/null && make -j"$(nproc)" install >/dev/null )

export PKG_CONFIG_LIBDIR="$PREFIX/lib/pkgconfig"
export PKG_CONFIG_PATH=
meson setup build-drm libdrm-2.4.124 --cross-file cross-android.txt \
	--prefix="$PREFIX" --libdir=lib --buildtype=release -Dtests=false \
	-Dman-pages=disabled -Dintel=disabled -Dradeon=disabled -Damdgpu=disabled \
	-Dnouveau=disabled -Dvmwgfx=disabled -Dcairo-tests=disabled >/dev/null
ninja -C build-drm install >/dev/null

meson setup build-mesa mesa-24.3.4 --cross-file cross-android.txt \
	--prefix="$PREFIX" --libdir=lib --buildtype=release \
	-Dc_args="-U__ANDROID__ -I$MESAB/stub" \
	-Dcpp_args="-U__ANDROID__ -I$MESAB/stub" \
	-Dplatforms= -Dgallium-drivers=panfrost -Dvulkan-drivers= \
	-Dglx=disabled -Dgbm=enabled -Degl=enabled -Dgles1=disabled \
	-Dgles2=enabled -Dopengl=true -Dglvnd=disabled -Dllvm=disabled \
	-Dzstd=disabled -Dxmlconfig=disabled -Dshared-glapi=enabled \
	-Dvalgrind=disabled -Dlibunwind=disabled -Dgallium-vdpau=disabled \
	-Dgallium-va=disabled -Dgallium-xa=disabled -Dgallium-nine=false \
	-Dgallium-opencl=disabled -Dbuild-tests=false >/dev/null
ninja -C build-mesa install >/dev/null

DEST="$BUILD/bundle/lib64/egl"
cp -L "$PREFIX/lib/libEGL.so.1.0.0" "$DEST/libEGL_mesa.so"
cp -L "$PREFIX/lib/libGLESv2.so.2.0.0" "$DEST/libGLESv2_mesa.so"
cp -L "$PREFIX/lib/libgallium-24.3.4.so" "$DEST/"
cp -L "$PREFIX/lib/libgbm.so.1.0.0" "$DEST/"
cp -L "$PREFIX/lib/libglapi.so.0.0.0" "$DEST/"
cp -L "$PREFIX/lib/libdrm.so.2" "$DEST/"
cp -L "$PREFIX/lib/libexpat.so.1" "$DEST/" 2>/dev/null || true
cp -L "$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" "$DEST/"
ln -sf libEGL_mesa.so "$DEST/libEGL.so.1"
ln -sf libEGL.so.1 "$DEST/libEGL.so"
ln -sf libGLESv2_mesa.so "$DEST/libGLESv2.so.2"
ln -sf libGLESv2.so.2 "$DEST/libGLESv2.so"
ln -sf libgbm.so.1.0.0 "$DEST/libgbm.so.1"
ln -sf libglapi.so.0.0.0 "$DEST/libglapi.so.0"
ln -sf libdrm.so.2 "$DEST/libdrm.so"

"$CROSS" -O2 -I"$PREFIX/include" -o "$BUILD/bundle/bin/gpu-gles" \
	"$ROOT/device/nikel/graphics/tests/gpu-gles.c" \
	-L"$DEST" -lEGL -lGLESv2 -lm
echo "built $BUILD/bundle"
