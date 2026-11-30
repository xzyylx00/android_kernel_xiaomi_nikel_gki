#!/bin/sh
# Read the nikel 6.6 continuous log from the eMMC /cache partition.
#
# device/nikel/init-probe.c keeps a raw, append-only log on /dev/mmcblk0p28
# (the cache partition has no filesystem).  A 512-byte superblock at offset 0
# holds the magic "NIKELGKI3" and the current end offset (u64 LE at +16).
set -u
ADB="${ADB:-adb}"
OUT="${1:-/tmp/nikel-cache.log}"
HDR="$OUT.hdr"

echo "== devices =="
$ADB devices

$ADB shell 'dd if=/dev/block/mmcblk0p28 bs=512 count=1 2>/dev/null' \
	| tr -d '\r' > "$HDR"

MAGIC=$(dd if="$HDR" bs=1 count=9 2>/dev/null)
if [ "$MAGIC" = "NIKELGKI3" ]; then
	echo "== v3 log, reading 1 MiB =="
else
	echo "== no v3 header, reading 1 MiB =="
fi
$ADB shell 'dd if=/dev/block/mmcblk0p28 bs=1048576 count=1 2>/dev/null' \
	| tr -d '\r' | tr -d '\000' > "$OUT"
rm -f "$HDR"

echo "== first lines =="
head -3 "$OUT"

echo "== markers =="
echo "  heartbeats: $(grep -c 'nikel-log: alive' "$OUT")"
echo "  online 0-9: $(grep -c 'nikel-log: online = 0-9' "$OUT")"
echo "  done      : $(grep -c 'streaming logger done' "$OUT")"
echo "== last lines =="
grep -a 'nikel-log:' "$OUT" | tail -5
