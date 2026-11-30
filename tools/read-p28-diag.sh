#!/bin/sh
# Read the v14 diagnostics from the raw cache partition (p28) in TWRP.
#
#   1 MiB : last 4 KiB of kmsg (paced snapshot)
#   2 MiB : /proc/<pid>/{wchan,syscall,stack} for init/apexd/ueventd
set -u
ADB="${ADB:-adb}"
OUT="${1:-/tmp/nikel-p28}"

echo "== devices =="
$ADB devices

mkdir -p "$OUT"
$ADB exec-out 'dd if=/dev/block/mmcblk0p28 bs=4096 skip=256 count=1 2>/dev/null' \
	> "$OUT/tail.bin"
$ADB exec-out 'dd if=/dev/block/mmcblk0p28 bs=4096 skip=512 count=1 2>/dev/null' \
	> "$OUT/proc.bin"

echo "== kmsg tail (p28+1MiB) =="
tr -d '\000' < "$OUT/tail.bin" | strings | tail -80

echo "== proc dump (p28+2MiB) =="
tr -d '\000' < "$OUT/proc.bin" | strings

echo "== raw files =="
ls -l "$OUT"
