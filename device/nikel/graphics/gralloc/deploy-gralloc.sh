#!/usr/bin/env bash
# Deploy and start the nikel AIDL allocator V2 + mapper V5 at runtime.
# No reboot, no flash.  /vendor is tmpfs on this device.
set -euo pipefail

HERE=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
ROOT=$(cd "$HERE/../../../.." && pwd)
ADB=${ADB:-adb}
OUT=$HERE/out

if [ ! -x "$OUT/android.hardware.graphics.allocator-service.nikel" ] ||
   [ ! -f "$OUT/mapper.nikel.so" ]; then
    echo "build outputs missing under $OUT; run ./build-gralloc.sh" >&2
    exit 1
fi

echo "== staging /vendor =="
$ADB shell 'mkdir -p /vendor/bin/hw /vendor/lib64/hw /vendor/etc/init /vendor/etc/vintf/manifest'
$ADB push "$OUT/android.hardware.graphics.allocator-service.nikel" \
    /vendor/bin/hw/android.hardware.graphics.allocator-service.nikel
$ADB push "$OUT/mapper.nikel.so" /vendor/lib64/hw/mapper.nikel.so
$ADB push "$HERE/android.hardware.graphics.allocator-service.nikel.rc" /vendor/etc/init/
$ADB push "$HERE/vintf/android.hardware.graphics.allocator-service.nikel.xml" /vendor/etc/vintf/manifest/
$ADB push "$HERE/vintf/mapper.nikel.xml" /vendor/etc/vintf/manifest/
$ADB shell 'chmod 0755 /vendor/bin/hw/android.hardware.graphics.allocator-service.nikel'
$ADB shell 'chmod 0644 /vendor/lib64/hw/mapper.nikel.so'

echo "== forcing servicemanager VINTF reload =="
# Runtime VINTF reload, same trick the composer uses.  No reboot needed.
$ADB shell 'touch /apex/apex-info-list.xml'

echo "== (re)starting allocator service =="
$ADB shell 'killall android.hardware.graphics.allocator-service.nikel 2>/dev/null || true'
sleep 1
# Run it in the background; adbd reparents it to init when the shell exits.
$ADB shell '/vendor/bin/hw/android.hardware.graphics.allocator-service.nikel \
    >/data/local/tmp/nikel-gralloc.log 2>&1 &'
sleep 2

$ADB shell 'service list' | grep -i 'android.hardware.graphics.allocator' || {
    echo "allocator service did not register; log:" >&2
    $ADB shell 'cat /data/local/tmp/nikel-gralloc.log' >&2 || true
    exit 1
}
echo "allocator registered"
$ADB shell 'cat /data/local/tmp/nikel-gralloc.log' || true
