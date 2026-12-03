#!/system/bin/sh
# On-device smoke test for the nikel lights HAL.
#
# Run as root:
#   sh /data/local/tmp/lights/test-lights-device.sh \
#       /data/local/tmp/lights/nikel-light-test-runtime
#
# It does not restart the framework.  It drives the HAL through AIDL and reads
# the sysfs attributes to prove the writes arrived.  Initial LED values are
# restored on exit.
set -u

CLIENT=${1:-/data/local/tmp/lights/nikel-light-test-runtime}
BACKLIGHT=/sys/class/backlight/nikel/brightness
BUTTON=/sys/class/leds/button-backlight/brightness
FLASH=/sys/class/leds/flashlight/brightness
SERVICE=android.hardware.light.ILights/default

FAILS=0
SKIPS=0

pass() { echo "PASS: $*"; }
fail() { echo "FAIL: $*"; FAILS=$((FAILS + 1)); }
skip() { echo "SKIP: $*"; SKIPS=$((SKIPS + 1)); }

read_int() {
    tr -d '\r\n' < "$1" 2>/dev/null
}

read_initial() {
    if [ -e "$1" ]; then
        read_int "$1"
    else
        echo ""
    fi
}

BACKLIGHT_INIT=$(read_initial "$BACKLIGHT")
BUTTON_INIT=$(read_initial "$BUTTON")
FLASH_INIT=$(read_initial "$FLASH")

restore() {
    echo
    echo "== restoring initial LED values (backlight='$BACKLIGHT_INIT' button='$BUTTON_INIT' flashlight='$FLASH_INIT') =="
    [ -n "$BACKLIGHT_INIT" ] && echo "$BACKLIGHT_INIT" > "$BACKLIGHT" 2>/dev/null || true
    [ -n "$BUTTON_INIT" ] && echo "$BUTTON_INIT" > "$BUTTON" 2>/dev/null || true
    [ -n "$FLASH_INIT" ] && echo "$FLASH_INIT" > "$FLASH" 2>/dev/null || true
}
trap restore EXIT INT TERM

expect() {
    label=$1
    expected=$2
    actual=$3
    if [ "$actual" = "$expected" ]; then
        pass "$label ($actual)"
    else
        fail "$label: expected '$expected', got '$actual'"
    fi
}

echo "== nikel lights HAL smoke test =="
echo "client:  $CLIENT"
echo "service: $SERVICE"
echo "initial: backlight='$BACKLIGHT_INIT' button='$BUTTON_INIT' flashlight='$FLASH_INIT'"
echo

echo "-- service check --"
if service check "$SERVICE" | grep -q found; then
    pass "servicemanager sees $SERVICE"
else
    fail "servicemanager does not see $SERVICE"
    echo "hal may not be running; aborting"
    exit 1
fi

echo
echo "-- framework views (informational; may be stale until a reboot) --"
echo "\$ cmd lights"
cmd lights 2>&1 || true
echo
echo "\$ dumpsys lights"
dumpsys lights 2>&1 | head -40 || true
echo
echo "Note: Android 15's lights service has no 'cmd lights' implementation;"
echo "'dumpsys lights' reflects the service bound by system_server at boot."
echo

echo "-- HAL getLights --"
"$CLIENT" list || fail "client list failed"

echo
echo "-- BACKLIGHT / NT35532 --"
if "$CLIENT" list 2>/dev/null | grep -q 'type=BACKLIGHT'; then
    if "$CLIENT" backlight 64; then
        expect "BACKLIGHT 64 -> $BACKLIGHT" 64 "$(read_int "$BACKLIGHT")"
    else
        fail "client backlight 64 failed"
    fi
    if "$CLIENT" backlight 200; then
        expect "BACKLIGHT 200 -> $BACKLIGHT" 200 "$(read_int "$BACKLIGHT")"
    else
        fail "client backlight 200 failed"
    fi
    if "$CLIENT" backlight 0; then
        expect "BACKLIGHT 0 -> $BACKLIGHT" 0 "$(read_int "$BACKLIGHT")"
    else
        fail "client backlight 0 failed"
    fi
else
    fail "BACKLIGHT light not advertised (nikel_backlight.ko missing?)"
fi

echo
echo "-- BUTTONS --"
if "$CLIENT" buttons on; then
    BTN=$(read_int "$BUTTON")
    expect "BUTTONS on -> $BUTTON" 255 "$BTN"
else
    fail "client buttons on failed"
fi
if "$CLIENT" buttons off; then
    BTN=$(read_int "$BUTTON")
    expect "BUTTONS off -> $BUTTON" 0 "$BTN"
else
    fail "client buttons off failed"
fi

echo
echo "-- KEYBOARD --"
if "$CLIENT" keyboard on; then
    BTN=$(read_int "$BUTTON")
    expect "KEYBOARD on -> $BUTTON" 255 "$BTN"
else
    fail "client keyboard on failed"
fi
if "$CLIENT" keyboard off; then
    BTN=$(read_int "$BUTTON")
    expect "KEYBOARD off -> $BUTTON" 0 "$BTN"
else
    fail "client keyboard off failed"
fi

echo
echo "-- CAMERA / LM3643 --"
if "$CLIENT" list 2>/dev/null | grep -q 'type=CAMERA'; then
    if "$CLIENT" camera on; then
        FL=$(read_int "$FLASH")
        expect "CAMERA on -> $FLASH" 255 "$FL"
    else
        fail "client camera on failed"
    fi
    if "$CLIENT" camera off; then
        FL=$(read_int "$FLASH")
        expect "CAMERA off -> $FLASH" 0 "$FL"
    else
        fail "client camera off failed"
    fi
else
    skip "CAMERA light not advertised (--without-camera?)"
fi

echo
echo "-- all off --"
"$CLIENT" all off || fail "client all off failed"
expect "BUTTONS after all off" 0 "$(read_int "$BUTTON")"
if [ -e "$FLASH" ]; then
    expect "FLASHLIGHT after all off" 0 "$(read_int "$FLASH")"
fi

echo
echo "-- HAL log tail --"
logcat -d -t 200 -s nikel-lights 2>/dev/null | tail -30 || true

echo
echo "== summary: failures=$FAILS skips=$SKIPS =="
[ "$FAILS" -eq 0 ]
