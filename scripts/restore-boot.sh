#!/bin/bash
# Restore the exact original nikel boot partition.
# Works from normal Android (su) or TWRP (root adbd).
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
ADB="${ADB:-adb}"
IMG="${1:-$ROOT/backup/boot-current-p21-16M.img}"

if [ ! -f "$IMG" ]; then
    echo "missing backup: $IMG" >&2
    exit 1
fi

$ADB wait-for-device
STATE="$($ADB get-state 2>/dev/null || true)"
echo "state: $STATE"

if [ "$STATE" = "recovery" ]; then
    DST=/tmp/nikel-restore.img
    $ADB push "$IMG" "$DST"
    $ADB shell "dd if=$DST of=/dev/block/mmcblk0p21 bs=1048576 count=16; sync"
else
    DST=/data/local/tmp/nikel-restore.img
    $ADB push "$IMG" "$DST"
    $ADB shell "su -c 'dd if=$DST of=/dev/block/mmcblk0p21 bs=1048576 count=16; sync'"
fi
echo "restored $IMG to mmcblk0p21"
