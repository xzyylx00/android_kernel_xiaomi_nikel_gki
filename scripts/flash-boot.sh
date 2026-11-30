#!/bin/bash
# Flash out/boot-ramlog-mmc.img to p21 via TWRP (adb recovery).
# The adbd bootstrap payload must already be at /data/nikel/adbd.img.
set -u
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
IMG="${1:-$ROOT/out/boot-ramlog-mmc.img}"
EXP=$(sha256sum "$IMG" | cut -d' ' -f1)
COUNT=$(( $(stat -c%s "$IMG") / 2048 ))
ADBD_SHA=028de01f70afe9d6774a4ee8395730d3f58958aa9685f2e9fe6ecb07f71c61f8

echo "image $IMG sha=$EXP count=$COUNT"
echo "waiting for TWRP (adb recovery)..."
for i in $(seq 1 1800); do
  st=$(adb get-state 2>/dev/null || true)
  [ "$st" = "recovery" ] && break
  sleep 1
done
st=$(adb get-state 2>/dev/null || true)
echo "adb state: $st"
[ "$st" = "recovery" ] || { echo "TWRP not detected"; exit 1; }

adb push "$IMG" /tmp/boot-nikel.img 2>&1 | tail -1
H=$(adb shell 'sha256sum /tmp/boot-nikel.img' | cut -d' ' -f1)
echo "staged: $H"
[ "$H" = "$EXP" ] || { echo "staged hash mismatch"; exit 1; }

adb shell "dd if=/tmp/boot-nikel.img of=/dev/block/mmcblk0p21 bs=2048 count=$COUNT; sync" 2>&1 | tail -2
H=$(adb shell "dd if=/dev/block/mmcblk0p21 bs=2048 count=$COUNT 2>/dev/null | sha256sum" | cut -d' ' -f1)
echo "p21: $H"
[ "$H" = "$EXP" ] || { echo "p21 hash mismatch"; exit 1; }

echo "adbd payload:"
adb shell 'sha256sum /data/nikel/adbd.img 2>/dev/null || echo MISSING'
echo "rebooting to system"
adb shell 'twrp reboot system' 2>&1 | tail -1
for i in $(seq 1 300); do
  st=$(adb get-state 2>/dev/null || true)
  [ "$st" = "device" ] && { echo "ANDROID ADB UP"; exit 0; }
  [ "$st" = "recovery" ] && [ $i -gt 30 ] && { echo "recovery returned"; exit 1; }
  sleep 1
done
exit 1
