#!/bin/sh
# Read the nikel 6.6 persistent log from the stock 3.18 kernel's pstore.
#
# nikel-ramlog writes the 6.6 kernel console into the MediaTek pstore console
# zone (0x444bf000).  When the phone is in TWRP (or Android) the stock 3.18
# kernel exposes the previous buffer as /sys/fs/pstore/console-ramoops.
set -u
ADB="${ADB:-adb}"
OUT="${1:-/tmp/nikel-pstore}"

mkdir -p "$OUT"
echo "== devices =="
$ADB devices

echo "== pstore files =="
$ADB shell 'ls -l /sys/fs/pstore/ 2>/dev/null' | tr -d '\r'

for f in console-ramoops bconsole-ramoops pmsg-ramoops-0 dmesg-ramoops-0; do
	$ADB shell "cat /sys/fs/pstore/$f 2>/dev/null" | tr -d '\r' > "$OUT/$f.txt" || true
done

echo "== sizes =="
wc -c "$OUT"/*.txt 2>/dev/null

echo "== interesting lines =="
grep -n -E 'nikel|msdc|mmc|pstore|ramoops|Kernel panic|Call trace' "$OUT"/*.txt 2>/dev/null | head -120
