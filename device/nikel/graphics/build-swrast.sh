#!/bin/sh
# Build Mesa's softpipe (pure software) GLES2 stack for Android aarch64 and
# package it with the offscreen gles test.  No frameworks/base or AOSP build
# is involved; it only needs the Mesa/libdrm sources already fetched by
# build-mesa.sh and the Android NDK.
#
# The result lands in build-gpu/swrast-bundle/:
#   lib64/egl/  EGL, GLESv2, libgallium (softpipe), libgbm, libglapi, libdrm
#   bin/        gles-offscreen, gpu-gles
#
# The bundle is source-only in git; binaries stay under build-gpu/.
set -eu

ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/../../.." && pwd)
BUILD=${BUILD:-"$ROOT/build-gpu"}
NDK=${ANDROID_NDK_HOME:?set ANDROID_NDK_HOME to NDK r27+}
CROSS="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang"
CROSSXX="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang++"
READELF="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-readelf"
MESAB="$BUILD/mesa-build"
SRC="$BUILD/mesa-src"
PREFIX="$MESAB/prefix-softpipe"
OUT="$BUILD/swrast-bundle"

[ -x "$CROSS" ] || { echo "missing $CROSS" >&2; exit 1; }
[ -d "$MESAB/mesa-24.3.4" ] || {
	echo "missing $MESAB/mesa-24.3.4 (run build-mesa.sh once)" >&2; exit 1; }
# libdrm/zlib/expat live in the Panfrost prefix produced by build-mesa.sh.
DEPS="$MESAB/prefix"

# Reuse the stub and cross file created by build-mesa.sh.
[ -f "$MESAB/cross-android.txt" ] || { echo "missing cross file" >&2; exit 1; }
[ -f "$MESAB/stub/cutils/trace.h" ] || { echo "missing cutils stub" >&2; exit 1; }

cd "$MESAB"
rm -rf build-swrast
export PKG_CONFIG_LIBDIR="$DEPS/lib/pkgconfig"
export PKG_CONFIG_PATH=
meson setup build-swrast mesa-24.3.4 --cross-file cross-android.txt \
	--prefix="$PREFIX" --libdir=lib --buildtype=release \
	-Dc_args="-U__ANDROID__ -I$MESAB/stub" \
	-Dcpp_args="-U__ANDROID__ -I$MESAB/stub" \
	-Dplatforms= -Dgallium-drivers=softpipe -Dvulkan-drivers= \
	-Dglx=disabled -Dgbm=enabled -Degl=enabled -Dgles1=disabled \
	-Dgles2=enabled -Dopengl=true -Dglvnd=disabled -Dllvm=disabled \
	-Dzstd=disabled -Dxmlconfig=disabled -Dshared-glapi=enabled \
	-Dvalgrind=disabled -Dlibunwind=disabled -Dgallium-vdpau=disabled \
	-Dgallium-va=disabled -Dgallium-xa=disabled -Dgallium-nine=false \
	-Dgallium-opencl=disabled -Dbuild-tests=false
ninja -C build-swrast -j"${JOBS:-2}"
ninja -C build-swrast install

DEST="$OUT/lib64/egl"
rm -rf "$OUT"
mkdir -p "$DEST" "$OUT/bin"

cp -L "$PREFIX/lib/libEGL.so.1.0.0" "$DEST/libEGL_mesa.so"
cp -L "$PREFIX/lib/libGLESv2.so.2.0.0" "$DEST/libGLESv2_mesa.so"
cp -L "$PREFIX/lib/libgallium-24.3.4.so" "$DEST/"
cp -L "$PREFIX/lib/libgbm.so.1.0.0" "$DEST/"
cp -L "$PREFIX/lib/libglapi.so.0.0.0" "$DEST/"
cp -L "$DEPS/lib/libdrm.so" "$DEST/libdrm.so.2"
cp -L "$DEPS/lib/libexpat.so.1" "$DEST/libexpat.so.1" 2>/dev/null || true
cp -L "$NDK/toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/libc++_shared.so" "$DEST/"

# The EGL DRI2 loader dlopens the versioned gallium driver by name.
ln -sf libEGL_mesa.so "$DEST/libEGL.so.1"
ln -sf libEGL.so.1 "$DEST/libEGL.so"
ln -sf libGLESv2_mesa.so "$DEST/libGLESv2.so.2"
ln -sf libGLESv2.so.2 "$DEST/libGLESv2.so"
ln -sf libgallium-24.3.4.so "$DEST/libgallium_dri.so"
ln -sf libgbm.so.1.0.0 "$DEST/libgbm.so.1"
ln -sf libglapi.so.0.0.0 "$DEST/libglapi.so.0"
ln -sf libdrm.so.2 "$DEST/libdrm.so"

for t in gles-offscreen gpu-gles; do
	src="$ROOT/device/nikel/graphics/tests/$t.c"
	[ -f "$src" ] || continue
	"$CROSS" -O2 -I"$PREFIX/include" -o "$OUT/bin/$t" "$src" \
		-L"$DEST" -lEGL -lGLESv2 -lm
done

echo "built $OUT"
"$READELF" -d "$DEST/libEGL_mesa.so" | grep NEEDED || true
ls -la "$DEST" "$OUT/bin"
