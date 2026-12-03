#!/system/bin/sh
# Install the goldfish/ranchu HIDL 7.1 audio payload on the cust partition.
#
# Run from TWRP (the Android init namespace hides /mnt/cust).  This script
# never formats p26; the ext4 "cust" filesystem must already exist.
#
#   adb push handoff/gpu/2026-12-02/audio/payload /tmp/audio-bundle
#   adb push device/nikel/graphics/install-audio-cust.sh /tmp/
#   adb shell sh /tmp/install-audio-cust.sh /tmp/audio-bundle
#
# At boot init.mt6797.rc bind-mounts /mnt/cust/audio/... over the empty
# placeholders in /vendor.
set -eu

DEV=/dev/block/mmcblk0p26
MNT=/mnt/cust
SRC=${1:-/data/local/tmp/audio-bundle}

if ! blkid "$DEV" 2>/dev/null | grep -q 'TYPE="ext4"'; then
	echo "$DEV is not ext4; refusing to format (install manually)" >&2
	exit 1
fi
if [ ! -f "$SRC/bin/hw/android.hardware.audio.service" ]; then
	echo "missing $SRC/bin/hw/android.hardware.audio.service" >&2
	exit 1
fi

mkdir -p "$MNT"
if grep -q " $MNT " /proc/mounts; then
	mount -o remount,rw "$MNT"
else
	mount -t ext4 -o rw "$DEV" "$MNT"
fi

rm -rf "$MNT/audio"
mkdir -p "$MNT/audio"
cp -a "$SRC/." "$MNT/audio/"
sync

mount -o remount,ro "$MNT"
echo "installed goldfish audio payload on $DEV:"
echo "  $MNT/audio/bin/hw/android.hardware.audio.service"
echo "  $MNT/audio/lib64/hw/"
echo "  $MNT/audio/lib64/"
echo "payload size: $(du -sh "$MNT/audio" | cut -f1)"
