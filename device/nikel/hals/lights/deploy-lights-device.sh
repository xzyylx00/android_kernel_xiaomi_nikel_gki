#!/bin/sh
# Deploy the nikel lights HAL to a booted device and run the smoke test.
#
# HOST-SIDE SCRIPT.  It only touches /vendor (adds new files), /data/local/tmp
# and the manually started HAL process.  It never reboots, never restarts
# system_server/zygote/servicemanager and never calls "stop"/"start".
#
# Usage:
#   ./deploy-lights-device.sh [--runtime|--vintf] [--without-camera] [--no-test]
#
#   --runtime        (default) stage the production vendor files, then run the
#                    system-stability -runtime binary so the service can be
#                    registered on an already-booted device.
#   --vintf          stage only the production vendor files; they take effect
#                    on the next boot (servicemanager caches VINTF at start).
#   --without-camera do not advertise the CAMERA/LM3643 light.
#   --no-test        do not run the on-device smoke test.
#
# Requires: adb root (uid 0) and a writable /vendor rootfs.
set -eu

ADB=${ADB:-adb}
SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)

# When this script is run from bundle/test, the vendor tree is ../vendor.
if [ -d "$SCRIPT_DIR/../vendor" ]; then
    BUNDLE=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
elif [ -n "${NIKEL_LIGHTS_BUNDLE:-}" ]; then
    BUNDLE=$NIKEL_LIGHTS_BUNDLE
else
    BUNDLE=$(CDPATH= cd -- "$SCRIPT_DIR/../../../.." && pwd)/build-gpu/lights/bundle
fi

MODE=runtime
CAMERA_ARGS=
RUN_TEST=1
for arg in "$@"; do
    case "$arg" in
        --runtime) MODE=runtime ;;
        --vintf) MODE=vintf ;;
        --without-camera) CAMERA_ARGS=--without-camera ;;
        --no-test) RUN_TEST=0 ;;
        -h|--help)
            sed -n '2,24p' "$0"
            exit 0 ;;
        *)
            echo "unknown argument: $arg" >&2
            exit 2 ;;
    esac
done

die() {
    echo "deploy-lights: $*" >&2
    exit 1
}

[ -d "$BUNDLE/vendor" ] || die "missing vendor bundle at $BUNDLE/vendor"
[ -x "$BUNDLE/vendor/bin/hw/android.hardware.light-service.nikel" ] || \
    die "missing production HAL binary in $BUNDLE/vendor"
[ -x "$BUNDLE/test/android.hardware.light-service.nikel-runtime" ] || \
    die "missing runtime HAL binary in $BUNDLE/test"
[ -x "$BUNDLE/test/nikel-light-test-runtime" ] || \
    die "missing runtime test client in $BUNDLE/test"

echo "== deploy-lights: waiting for device =="
"$ADB" wait-for-device

ADB_UID=$("$ADB" shell id -u 2>/dev/null | tr -d '\r')
[ "$ADB_UID" = "0" ] || die "adb shell is uid '$ADB_UID', not root; run 'adb root' first"

echo "== deploy-lights: staging production vendor files =="
"$ADB" shell 'mkdir -p /vendor/bin/hw /vendor/etc/init /vendor/etc/vintf/manifest'
"$ADB" push "$BUNDLE/vendor/bin/hw/android.hardware.light-service.nikel" \
    /vendor/bin/hw/android.hardware.light-service.nikel
"$ADB" push "$BUNDLE/vendor/etc/init/android.hardware.light-service.nikel.rc" \
    /vendor/etc/init/android.hardware.light-service.nikel.rc
"$ADB" push "$BUNDLE/vendor/etc/vintf/manifest/android.hardware.light-service.nikel.xml" \
    /vendor/etc/vintf/manifest/android.hardware.light-service.nikel.xml
"$ADB" shell 'chmod 0755 /vendor/bin/hw/android.hardware.light-service.nikel; chmod 0644 /vendor/etc/init/android.hardware.light-service.nikel.rc /vendor/etc/vintf/manifest/android.hardware.light-service.nikel.xml'

if [ "$MODE" = vintf ]; then
    echo
    echo "== deploy-lights: production files staged; VINTF takes effect at next boot =="
    echo "The running servicemanager cached the device manifest at boot, so the"
    echo "vintf-stable service cannot be registered until the device boots the"
    echo "image containing this fragment.  No reboot was performed by this script."
    "$ADB" shell 'ls -l /vendor/bin/hw/android.hardware.light-service.nikel /vendor/etc/init/android.hardware.light-service.nikel.rc /vendor/etc/vintf/manifest/android.hardware.light-service.nikel.xml'
    exit 0
fi

echo
echo "== deploy-lights: pushing runtime (system-stability) smoke-test HAL =="
"$ADB" shell 'mkdir -p /data/local/tmp/lights'
"$ADB" push "$BUNDLE/test/android.hardware.light-service.nikel-runtime" \
    /vendor/bin/hw/android.hardware.light-service.nikel-runtime
"$ADB" push "$BUNDLE/test/nikel-light-test-runtime" \
    /data/local/tmp/lights/nikel-light-test-runtime
"$ADB" push "$BUNDLE/test/test-lights-device.sh" \
    /data/local/tmp/lights/test-lights-device.sh
"$ADB" push "$BUNDLE/test/deploy-lights-device.sh" \
    /data/local/tmp/lights/deploy-lights-device.sh
"$ADB" shell 'chmod 0755 /vendor/bin/hw/android.hardware.light-service.nikel-runtime /data/local/tmp/lights/nikel-light-test-runtime /data/local/tmp/lights/test-lights-device.sh'

echo "== deploy-lights: stopping any previous smoke-test instance =="
"$ADB" shell "pkill -f '^/vendor/bin/hw/android.hardware.light-service.nikel-runtime' 2>/dev/null || true"

echo "== deploy-lights: starting runtime HAL =="
"$ADB" shell "cd /data/local/tmp/lights && nohup /vendor/bin/hw/android.hardware.light-service.nikel-runtime $CAMERA_ARGS </dev/null >hal.log 2>&1 &"
sleep 1

echo "== deploy-lights: service check =="
CHECK=$("$ADB" shell 'service check android.hardware.light.ILights/default' | tr -d '\r')
echo "$CHECK"
case "$CHECK" in
    *found*) ;;
    *)
        echo "deploy-lights: service was not registered; hal.log follows" >&2
        "$ADB" shell 'cat /data/local/tmp/lights/hal.log' >&2 || true
        exit 1 ;;
esac

if [ "$RUN_TEST" = 1 ]; then
    echo
    echo "== deploy-lights: running on-device smoke test =="
    "$ADB" shell 'sh /data/local/tmp/lights/test-lights-device.sh /data/local/tmp/lights/nikel-light-test-runtime' || \
        echo "deploy-lights: smoke test reported failures (see output above)" >&2
fi

echo
echo "== deploy-lights: HAL log =="
"$ADB" shell 'cat /data/local/tmp/lights/hal.log' || true
echo
echo "== deploy-lights: done =="
echo "Runtime HAL left running for inspection.  Stop it with:"
echo "  adb shell pkill -f android.hardware.light-service.nikel-runtime"
echo "The production binary/rc/VINTF fragment are staged in /vendor for the next boot."
