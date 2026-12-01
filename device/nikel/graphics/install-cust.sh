#!/system/bin/sh
# Run from TWRP or Android root.  Formats the unused cust partition once and
# installs the GPU userspace bundle from /tmp/gpu-bundle.
set -eu
DEV=/dev/block/mmcblk0p26
MNT=/mnt/cust
SRC=${1:-/tmp/gpu-bundle}

mkdir -p "$MNT"
if ! blkid "$DEV" 2>/dev/null | grep -q ext4; then
	mke2fs -t ext4 -L nikel-gpu "$DEV"
fi
mount -t ext4 "$DEV" "$MNT"
mkdir -p "$MNT/gpu/lib64/egl" "$MNT/gpu/bin"
cp -a "$SRC/lib64/egl/." "$MNT/gpu/lib64/egl/"
cp -a "$SRC/bin/." "$MNT/gpu/bin/"
sync
echo "installed GPU bundle on $DEV at $MNT"
