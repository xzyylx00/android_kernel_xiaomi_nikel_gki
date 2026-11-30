#!/bin/bash
# Capture the failed boot's persistent logs from TWRP without flashing.
# pstore holds the last kernel boot; p28 carries the streaming first-stage log.
set -u
OUT="${1:-/tmp/opencode/nikel-logs-$(date +%s)}"
mkdir -p "$OUT"
echo "waiting for TWRP..."
for i in $(seq 1 1800); do
  st=$(adb get-state 2>/dev/null || true)
  [ "$st" = "recovery" ] && break
  sleep 1
done
st=$(adb get-state 2>/dev/null || true)
[ "$st" = "recovery" ] || { echo "TWRP not detected"; exit 1; }
adb shell 'for f in /sys/fs/pstore/*; do echo "===== $f"; cat "$f"; done' > "$OUT/pstore.txt" 2>&1
adb pull /dev/block/mmcblk0p28 "$OUT/p28.raw" >/dev/null 2>&1 || \
  adb shell 'dd if=/dev/block/mmcblk0p28 bs=1048576 skip=16 count=1 2>/dev/null' > "$OUT/p28.raw" 2>/dev/null
strings -n 5 "$OUT/p28.raw" > "$OUT/p28.txt" 2>/dev/null
wc -c "$OUT"/* 2>/dev/null
echo "saved to $OUT"
