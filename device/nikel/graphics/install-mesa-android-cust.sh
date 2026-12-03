#!/system/bin/sh
# Install the Mesa Panfrost Android EGL bundle and the gralloc mapper on the
# cust partition.
#
# Run from Android root or TWRP.  This script never formats the partition;
# p26 must already contain the ext4 "cust" filesystem.
#
#   adb push build-gpu/mesa-android-bundle /data/local/tmp/mesa-android
#   adb push build-gpu/gralloc-bundle/vendor /data/local/tmp/gralloc-bundle/vendor
#   adb push device/nikel/graphics/install-mesa-android-cust.sh /data/local/tmp/
#   adb shell sh /data/local/tmp/install-mesa-android-cust.sh \
#       /data/local/tmp/mesa-android /data/local/tmp/gralloc-bundle/vendor
#
# The boot-time vendor rc mounts p26 read-only at /mnt/cust and bind-mounts
# /mnt/cust/gpu/lib64/egl over /vendor/lib64/egl, plus
# /mnt/cust/gpu/lib64/hw/mapper.nikel.so over
# /vendor/lib64/hw/mapper.nikel.so.
set -eu

DEV=/dev/block/mmcblk0p26
MNT=/mnt/cust
SRC=${1:-/data/local/tmp/mesa-android}
HAL_SRC=${2:-/data/local/tmp/gralloc-bundle/vendor}

if ! blkid "$DEV" 2>/dev/null | grep -q 'TYPE="ext4"'; then
	echo "$DEV is not ext4; refusing to format (install the bundle manually)" >&2
	exit 1
fi
if [ ! -f "$SRC/lib64/egl/libEGL_mt6797.so" ]; then
	echo "missing $SRC/lib64/egl/libEGL_mt6797.so" >&2
	exit 1
fi

mkdir -p "$MNT"
if grep -q " $MNT " /proc/mounts; then
	mount -o remount,rw "$MNT"
else
	mount -t ext4 -o rw "$DEV" "$MNT"
fi

rm -rf "$MNT/gpu/lib64/egl" "$MNT/gpu/bin"
mkdir -p "$MNT/gpu/lib64/egl" "$MNT/gpu/bin" "$MNT/gpu/lib64/hw"
cp -a "$SRC/lib64/egl/." "$MNT/gpu/lib64/egl/"
# Older installs left the mapper under lib64/egl/hw; remove that stale dir.
rm -rf "$MNT/gpu/lib64/egl/hw"
cp -a "$SRC/bin/." "$MNT/gpu/bin/"
# The mapper is a normal /vendor/lib64/hw HAL library.
if [ -f "$HAL_SRC/lib64/hw/mapper.nikel.so" ]; then
	cp -f "$HAL_SRC/lib64/hw/mapper.nikel.so" "$MNT/gpu/lib64/hw/"
else
	echo "warning: missing $HAL_SRC/lib64/hw/mapper.nikel.so" >&2
fi
sync

mount -o remount,ro "$MNT"
echo "installed Mesa Android EGL and mapper on $DEV:"
echo "  $MNT/gpu/lib64/egl/libEGL_mt6797.so"
echo "  $MNT/gpu/lib64/hw/mapper.nikel.so"
