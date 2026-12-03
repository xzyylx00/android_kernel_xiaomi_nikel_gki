#!/system/bin/sh
# On-device smoke test for nikel-hps.  Run as root on the phone.
#
# This script is NOT executed by the host build.  It only drives the
# userspace daemon through its normal control files; it does not write
# raw CPU registers, p27, or any partition.
#
#   ./test-hps-device.sh [--timeout SECONDS]
set -eu

BIN=${BIN:-/vendor/bin/nikel-hps}
STATE=${STATE:-/data/misc/nikel-hps}
TIMEOUT=40

while [ $# -gt 0 ]; do
    case "$1" in
    --timeout) TIMEOUT=$2; shift 2 ;;
    *) echo "usage: $0 [--timeout SECONDS]" >&2; exit 2 ;;
    esac
done

if [ "$(id -u)" != "0" ]; then
    echo "must run as root" >&2
    exit 1
fi
if [ ! -x "$BIN" ]; then
    echo "missing $BIN" >&2
    exit 1
fi
if ! ps -A | grep -q '[n]ikel-hps daemon'; then
    echo "nikel-hps daemon is not running" >&2
    exit 1
fi

online_cpu() {
    cat "/sys/devices/system/cpu/cpu$1/online" 2>/dev/null || echo 1
}

wait_cpu() {
    cpu=$1
    want=$2
    n=0
    while [ "$n" -lt "$TIMEOUT" ]; do
        if [ "$(online_cpu "$cpu")" = "$want" ]; then
            echo "cpu$cpu=$want after ${n}s"
            return 0
        fi
        sleep 1
        n=$((n + 1))
    done
    echo "TIMEOUT: cpu$cpu is $(online_cpu "$cpu"), wanted $want" >&2
    return 1
}

echo "===== initial status"
"$BIN" status || true
echo "online=$(cat /sys/devices/system/cpu/online)"

# The daemon waits for sys.boot_completed + start_delay_s before its first
# write.  If this test is run immediately after boot, give it that time.
SETTLE=$("$BIN" show-config 2>/dev/null |
	sed -n 's/^start_delay_s=//p' | head -1)
[ -n "$SETTLE" ] || SETTLE=0
if [ "$SETTLE" -gt 0 ]; then
    echo "waiting ${SETTLE}s for the daemon settle delay"
    sleep $((SETTLE + 2))
fi

echo "===== powersave: expect cpu8 and cpu9 offline"
"$BIN" mode powersave
wait_cpu 9 0
wait_cpu 8 0
"$BIN" status | grep -E 'mode=|a72_online=|last_action=' || true

echo "===== performance: expect cpu8 and cpu9 online"
"$BIN" mode performance
wait_cpu 8 1
wait_cpu 9 1
"$BIN" status | grep -E 'mode=|a72_online=|last_action=' || true

echo "===== balanced: leave the daemon in the default mode"
"$BIN" mode balanced
sleep 2
"$BIN" status | grep -E 'mode=|a72_online=|a53_busy_pct=|sys_busy_pct=|reason=' || true
echo "online=$(cat /sys/devices/system/cpu/online)"

echo "===== PASS"
