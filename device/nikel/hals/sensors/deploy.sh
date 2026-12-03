#!/bin/sh
# Deploy and manually start the nikel sensors HAL.
#
# Usage:
#   ./deploy.sh              # stage production files, try the VINTF binary
#   ./deploy.sh --runtime    # start the system-stability test binary instead
#
# This script never reboots, never restarts system_server/zygote and never
# stops/starts Android services.  It only pushes files and starts the sensors
# HAL process manually.
#
# Background:
#   - Servicemanager only accepts the production (VINTF-stable) binary after
#     the VINTF fragment was visible at servicemanager start, i.e. after a
#     boot.  A runtime start of the production binary is expected to fail with
#     "VINTF declaration error"; the script reports that and exits 3.
#   - The --runtime binary is the same code built without
#     BINDER_STABILITY_SUPPORT, so it registers with the system stability and
#     servicemanager accepts it on an already-booted device.  It is only for
#     direct smoke testing; sensorservice itself also calls
#     AServiceManager_isDeclared(), so the framework still ignores it until a
#     reboot with the VINTF fragment.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../../../.." && pwd)
BUNDLE=${BUNDLE:-"$ROOT/build-gpu/sensors/bundle"}
ADB=${ADB:-adb}
MODE=production
case "${1:-}" in
    --runtime) MODE=runtime ;;
    --production|"") ;;
    *) echo "usage: $0 [--runtime|--production]" >&2; exit 2 ;;
esac

BIN="$BUNDLE/vendor/bin/hw/android.hardware.sensors-service.nikel"
RC="$BUNDLE/vendor/etc/init/android.hardware.sensors-service.nikel.rc"
VINTF="$BUNDLE/vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml"
RUNTIME="$BUNDLE/test/android.hardware.sensors-service.nikel-runtime"
SMOKE="$BUNDLE/test/sensors_hal_smoke"
SMOKE_RUNTIME="$BUNDLE/test/sensors_hal_smoke-runtime"

for f in "$BIN" "$RC" "$VINTF" "$RUNTIME" "$SMOKE" "$SMOKE_RUNTIME"; do
    if [ ! -f "$f" ]; then
        echo "deploy-sensors: missing $f (run build-sensors.sh first)" >&2
        exit 1
    fi
done

echo "deploy-sensors: waiting for device"
"$ADB" wait-for-device
UID=$("$ADB" shell id -u 2>/dev/null | tr -d '\r' || true)
if [ "$UID" != "0" ]; then
    # adbd may re-enumerate the USB device; only do this if not already root.
    "$ADB" root >/dev/null 2>&1 || true
    "$ADB" wait-for-device
fi

if ! "$ADB" shell 'test -w /vendor/bin' >/dev/null 2>&1; then
    echo "deploy-sensors: /vendor is not writable." >&2
    echo "  Mount/remount /vendor read-write manually, then re-run." >&2
    echo "  This script deliberately does not remount or reboot anything." >&2
    exit 2
fi

echo "deploy-sensors: staging production binary, init rc and VINTF fragment"
"$ADB" push "$BIN" /vendor/bin/hw/android.hardware.sensors-service.nikel
"$ADB" push "$RC" /vendor/etc/init/android.hardware.sensors-service.nikel.rc
"$ADB" push "$VINTF" /vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml
"$ADB" shell chmod 0755 /vendor/bin/hw/android.hardware.sensors-service.nikel
"$ADB" shell chmod 0644 /vendor/etc/init/android.hardware.sensors-service.nikel.rc
"$ADB" shell chmod 0644 /vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml
"$ADB" shell 'command -v restorecon >/dev/null 2>&1 && restorecon -RF /vendor/bin/hw/android.hardware.sensors-service.nikel /vendor/etc/init/android.hardware.sensors-service.nikel.rc /vendor/etc/vintf/manifest/android.hardware.sensors-service.nikel.xml || true'

echo "deploy-sensors: pushing runtime/test helpers to /data/local/tmp"
"$ADB" push "$RUNTIME" /data/local/tmp/android.hardware.sensors-service.nikel-runtime
"$ADB" push "$SMOKE" /data/local/tmp/sensors_hal_smoke
"$ADB" push "$SMOKE_RUNTIME" /data/local/tmp/sensors_hal_smoke-runtime
"$ADB" shell chmod 0755 /data/local/tmp/android.hardware.sensors-service.nikel-runtime \
    /data/local/tmp/sensors_hal_smoke /data/local/tmp/sensors_hal_smoke-runtime

echo "deploy-sensors: stopping any previous manual instance"
"$ADB" shell 'pkill -f "[a]ndroid.hardware.sensors-service.nikel" 2>/dev/null || true'
sleep 1

if [ "$MODE" = runtime ]; then
    echo "deploy-sensors: starting the system-stability RUNTIME binary"
    "$ADB" shell 'cd /data/local/tmp && nohup /data/local/tmp/android.hardware.sensors-service.nikel-runtime >/data/local/tmp/sensors-hal-runtime.log 2>&1 &'
else
    echo "deploy-sensors: starting the PRODUCTION binary manually"
    "$ADB" shell 'cd /data/local/tmp && nohup /vendor/bin/hw/android.hardware.sensors-service.nikel >/data/local/tmp/sensors-hal.log 2>&1 &'
fi
sleep 2

echo "deploy-sensors: service check"
SERVICE_OK=1
"$ADB" shell 'service check android.hardware.sensors.ISensors/default' || SERVICE_OK=0

echo "deploy-sensors: process"
"$ADB" shell 'ps -A -o PID,NAME | grep -E "sensors-service|sensors-hal" || true'

echo "deploy-sensors: HAL log"
if [ "$MODE" = runtime ]; then
    "$ADB" shell 'cat /data/local/tmp/sensors-hal-runtime.log 2>/dev/null || true'
else
    "$ADB" shell 'cat /data/local/tmp/sensors-hal.log 2>/dev/null || true'
fi

echo "deploy-sensors: recent logcat"
"$ADB" logcat -d -s NikelSensors:S sensors-hal-nikel:S 2>/dev/null | tail -60 || true

if [ "$SERVICE_OK" = 0 ]; then
    if [ "$MODE" = runtime ]; then
        cat <<'EOF'

deploy-sensors: the runtime service is NOT registered either.
Check /data/local/tmp/sensors-hal-runtime.log and logcat.  This is not the
normal VINTF case; the runtime binary should register without a manifest entry.
EOF
        exit 4
    fi
    cat <<'EOF'

deploy-sensors: the production service is NOT registered.

Expected reason: servicemanager validates VINTF-stable AIDL registrations
against the device manifest it loaded at startup.  The fragment is now on
/vendor but will only be seen after the next boot.  Do NOT reboot from this
script.

To validate the HAL code now, without a reboot, run:
    ./deploy.sh --runtime
and then:
    adb shell /data/local/tmp/sensors_hal_smoke-runtime 8

The framework (sensorservice) will still ignore the service until a boot with
the VINTF fragment, because AidlSensorHalWrapper::connect() calls
AServiceManager_isDeclared().
EOF
    exit 3
fi

echo "deploy-sensors: service registered ($MODE)"
if [ "$MODE" = runtime ]; then
    echo "deploy-sensors: running the runtime smoke client"
    "$ADB" shell '/data/local/tmp/sensors_hal_smoke-runtime 8' || true
else
    echo "deploy-sensors: running the production smoke client"
    "$ADB" shell '/data/local/tmp/sensors_hal_smoke 8' || true
fi
