#!/bin/sh
# Exercise the nikel sensors HAL on a running device.
#
# Read-only with respect to Android services: it queries sensorservice and runs
# the standalone smoke client.  It never reboots or restarts anything.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../../../.." && pwd)
BUNDLE=${1:-"$ROOT/build-gpu/sensors/bundle"}
ADB=${ADB:-adb}
SMOKE="$BUNDLE/test/sensors_hal_smoke"

"$ADB" wait-for-device

echo "== service check android.hardware.sensors.ISensors/default"
"$ADB" shell 'service check android.hardware.sensors.ISensors/default' || true

echo
echo "== cmd sensorservice get-sensor-list"
"$ADB" shell 'cmd sensorservice get-sensor-list' 2>&1 | head -80 || true

echo
echo "== dumpsys sensorservice (head)"
"$ADB" shell 'dumpsys sensorservice' 2>&1 | head -140 || true

echo
echo "== activate accel(1) mag(2) light(4) prox(5)"
for handle in 1 2 4 5; do
    "$ADB" shell "cmd sensorservice activate $handle" 2>&1 || true
done

echo
echo "== listen accel(1) for 5 s"
timeout 8 "$ADB" shell 'cmd sensorservice listen 1' 2>&1 | head -30 || true

echo
echo "== standalone smoke client (direct ISensors + FMQ)"
if [ -f "$SMOKE" ]; then
    "$ADB" push "$SMOKE" /data/local/tmp/sensors_hal_smoke >/dev/null
    "$ADB" shell chmod 0755 /data/local/tmp/sensors_hal_smoke
    if [ -f "$BUNDLE/test/sensors_hal_smoke-runtime" ]; then
        "$ADB" push "$BUNDLE/test/sensors_hal_smoke-runtime" \
            /data/local/tmp/sensors_hal_smoke-runtime >/dev/null
        "$ADB" shell chmod 0755 /data/local/tmp/sensors_hal_smoke-runtime
    fi
    "$ADB" shell '/data/local/tmp/sensors_hal_smoke 8' 2>&1 | head -120 || {
        echo "vintf smoke client failed; trying the runtime client"
        "$ADB" shell '/data/local/tmp/sensors_hal_smoke-runtime 8' 2>&1 | head -120 || true
    }
else
    echo "smoke client not found at $SMOKE"
fi

echo
echo "== HAL log"
"$ADB" shell 'cat /data/local/tmp/sensors-hal.log 2>/dev/null || true' | tail -60

echo
echo "== logcat (NikelSensors / sensors-hal / sensorservice errors)"
"$ADB" logcat -d -s NikelSensors:S sensors-hal-nikel:S SensorService:S 2>/dev/null | tail -80 || true

echo
echo "test-sensors: done"
