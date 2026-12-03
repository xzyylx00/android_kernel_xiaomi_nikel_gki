#!/bin/sh
# Build nikel-hps (MT6797 A72 userspace hotplug policy).
#
# Host-side only.  Produces:
#   bundle/vendor/bin/nikel-hps
#   bundle/vendor/etc/init/nikel-hps.rc
#   bundle/vendor/etc/nikel-hps/nikel-hps.conf.example
#   bundle/test/test-hps-device.sh
#   bundle/source/nikel-hps-src-<date>.tar.gz
#
# No adb, no device access, no kernel/KMI changes.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../../../.." && pwd)
NDK=${ANDROID_NDK_HOME:-"$ROOT/build-gpu/android-ndk-r27c"}
HOSTCC=${HOSTCC:-cc}
OUT=${NIKEL_HPS_BUILD:-"$ROOT/build-gpu/hps"}
BUNDLE="$OUT/bundle"

CC="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/aarch64-linux-android35-clang"
STRIP="$NDK/toolchains/llvm/prebuilt/linux-x86_64/bin/llvm-strip"

if [ ! -x "$CC" ]; then
    echo "build-hps: missing NDK clang: $CC" >&2
    echo "build-hps: set ANDROID_NDK_HOME or install NDK r27c" >&2
    exit 1
fi

COMMON_FLAGS="-std=gnu11 -O2 -Wall -Wextra -Wno-format-truncation"

echo "build-hps: repository $ROOT"
echo "build-hps: NDK        $NDK"
echo "build-hps: output     $OUT"

rm -rf "$OUT"
mkdir -p "$OUT/host" "$BUNDLE/vendor/bin" "$BUNDLE/vendor/etc/init" \
         "$BUNDLE/vendor/etc/nikel-hps" "$BUNDLE/test" "$BUNDLE/source"

echo "build-hps: host policy self-test"
$HOSTCC $COMMON_FLAGS -o "$OUT/host/hps-policy-selftest" \
    "$SCRIPT_DIR/hps_policy.c" "$SCRIPT_DIR/hps_selftest.c"
"$OUT/host/hps-policy-selftest"

echo "build-hps: host daemon (parser/CLI test build)"
$HOSTCC $COMMON_FLAGS -o "$OUT/host/nikel-hps-host" \
    "$SCRIPT_DIR/nikel-hps.c" "$SCRIPT_DIR/hps_policy.c"

# ---------------------------------------------------------------------------
# Host smoke test: fake sysfs, no real CPU is touched.
# ---------------------------------------------------------------------------
FAKE="$OUT/host/fake"
rm -rf "$FAKE"
mkdir -p "$FAKE/sys/devices/system/cpu" "$FAKE/state"
printf '0-9\n' > "$FAKE/sys/devices/system/cpu/present"
printf '0-9\n' > "$FAKE/sys/devices/system/cpu/online"
for n in 1 2 3 4 5 6 7 8 9; do
    mkdir -p "$FAKE/sys/devices/system/cpu/cpu$n"
    printf '1\n' > "$FAKE/sys/devices/system/cpu/cpu$n/online"
done
{
    printf 'cpu  0 0 0 0 0 0 0 0 0 0\n'
    for n in 0 1 2 3 4 5 6 7 8 9; do
        printf 'cpu%d 0 0 0 0 0 0 0 0 0 0\n' "$n"
    done
} > "$FAKE/stat"
printf '0.50 0.40 0.30 1/100 1234\n' > "$FAKE/loadavg"

echo "build-hps: host once/dry-run"
# A writer keeps /proc/stat busy counters moving so the daemon sees a real
# delta instead of an all-zero sample.
(
    i=0
    while [ "$i" -lt 15 ]; do
        {
            printf 'cpu  0 0 0 0 0 0 0 0 0 0\n'
            for n in 0 1 2 3 4 5 6 7 8 9; do
                printf 'cpu%d %d 0 0 0 0 0 0 0 0 0\n' \
                    "$n" "$((100 + i * 20))"
            done
        } > "$FAKE/stat.tmp"
        mv "$FAKE/stat.tmp" "$FAKE/stat"
        i=$((i + 1))
        sleep 0.15
    done
) &
FAKE_WRITER=$!
"$OUT/host/nikel-hps-host" once --samples 1 --no-wait-boot \
    --sys-root "$FAKE" --proc-stat "$FAKE/stat" \
    --proc-loadavg "$FAKE/loadavg" --state-dir "$FAKE/state" \
    --log-stderr > "$OUT/host/once.log" 2>&1 || true
wait "$FAKE_WRITER" 2>/dev/null || true
cat "$OUT/host/once.log"
grep -q 'online=0-9' "$OUT/host/once.log"
grep -q 'a72=2' "$OUT/host/once.log"

echo "build-hps: host daemon powersave write test"
FAKE2="$OUT/host/fake2"
mkdir -p "$FAKE2/sys/devices/system/cpu" "$FAKE2/state"
printf '0-9\n' > "$FAKE2/sys/devices/system/cpu/present"
# No aggregate "online" file: force the per-CPU fallback so the daemon sees
# the changes it makes to the fake cpuN/online files.
for n in 1 2 3 4 5 6 7 8 9; do
    mkdir -p "$FAKE2/sys/devices/system/cpu/cpu$n"
    printf '1\n' > "$FAKE2/sys/devices/system/cpu/cpu$n/online"
done
cp "$FAKE/stat" "$FAKE2/stat"
cp "$FAKE/loadavg" "$FAKE2/loadavg"
cat > "$FAKE2/state/config" <<'EOF'
enabled=1
dry_run=0
sample_ms=200
start_delay_s=0
max_boot_wait_s=0
dwell_ms=0
offline_cooldown_ms=0
status_interval_s=1
log_actions=1
EOF
printf 'powersave\n' > "$FAKE2/state/mode"
timeout 4 "$OUT/host/nikel-hps-host" daemon --no-wait-boot \
    --sys-root "$FAKE2" --proc-stat "$FAKE2/stat" \
    --proc-loadavg "$FAKE2/loadavg" --state-dir "$FAKE2/state" \
    --log-stderr > "$OUT/host/daemon.log" 2>&1 || true
cat "$OUT/host/daemon.log"
test "$(cat "$FAKE2/sys/devices/system/cpu/cpu8/online")" = "0"
test "$(cat "$FAKE2/sys/devices/system/cpu/cpu9/online")" = "0"
grep -q 'mode=powersave' "$FAKE2/state/status"
grep -q 'a72_online=0' "$FAKE2/state/status"

echo "build-hps: host first-boot seed/dry-run test"
FAKE3="$OUT/host/fake3"
mkdir -p "$FAKE3/vendor/etc/nikel-hps" "$FAKE3/state" \
         "$FAKE3/sys/devices/system/cpu"
printf '0-9\n' > "$FAKE3/sys/devices/system/cpu/present"
for n in 1 2 3 4 5 6 7 8 9; do
    mkdir -p "$FAKE3/sys/devices/system/cpu/cpu$n"
    printf '1\n' > "$FAKE3/sys/devices/system/cpu/cpu$n/online"
done
cp "$FAKE/stat" "$FAKE3/stat"
cp "$FAKE/loadavg" "$FAKE3/loadavg"
cat > "$FAKE3/vendor/etc/nikel-hps/nikel-hps.conf" <<'EOF'
enabled=1
dry_run=1
mode=powersave
sample_ms=100
start_delay_s=0
max_boot_wait_s=0
dwell_ms=0
offline_cooldown_ms=0
status_interval_s=1
log_actions=1
EOF
timeout 2 "$OUT/host/nikel-hps-host" daemon --no-wait-boot \
    --sys-root "$FAKE3" --proc-stat "$FAKE3/stat" \
    --proc-loadavg "$FAKE3/loadavg" --state-dir "$FAKE3/state" \
    --log-stderr > "$OUT/host/seed.log" 2>&1 || true
cat "$OUT/host/seed.log"
test -f "$FAKE3/state/config"
test -f "$FAKE3/state/mode"
grep -q '^dry_run=1$' "$FAKE3/state/config"
test "$(cat "$FAKE3/state/mode")" = "powersave"
grep -q '^dry_run=1$' "$FAKE3/state/status"
grep -q '^mode=powersave$' "$FAKE3/state/status"
# Safe first boot: no CPU online file may have been written.
test "$(cat "$FAKE3/sys/devices/system/cpu/cpu8/online")" = "1"
test "$(cat "$FAKE3/sys/devices/system/cpu/cpu9/online")" = "1"

# ---------------------------------------------------------------------------
# Target build: static ET_EXEC, no runtime libraries.
# ---------------------------------------------------------------------------
# gpu019 shipped a static-PIE build, but static-PIE binaries segfault at
# startup on this kernel/userspace combination (SIGSEGV at si_addr=NULL
# immediately after execve/getpid, before main).  A plain static ET_EXEC
# works and still has no runtime dependencies.  Do not switch this back to
# -static-pie without re-testing on the phone.
echo "build-hps: target static ET_EXEC"
$CC $COMMON_FLAGS -static -o "$BUNDLE/vendor/bin/nikel-hps" \
    "$SCRIPT_DIR/nikel-hps.c" "$SCRIPT_DIR/hps_policy.c"
"$STRIP" --strip-unneeded "$BUNDLE/vendor/bin/nikel-hps"

# Static-PIE binaries segfaulted on this device before main (gpu019).
# Refuse to stage anything that is not a plain ET_EXEC.
if ! readelf -h "$BUNDLE/vendor/bin/nikel-hps" | grep -q 'Type:.*EXEC'; then
    echo "build-hps: ERROR: target is not ET_EXEC; static PIE is unsafe here" >&2
    exit 1
fi

cp "$SCRIPT_DIR/nikel-hps.rc" \
   "$BUNDLE/vendor/etc/init/nikel-hps.rc"
cp "$SCRIPT_DIR/nikel-hps.conf.default" \
   "$BUNDLE/vendor/etc/nikel-hps/nikel-hps.conf"
cp "$SCRIPT_DIR/nikel-hps.conf.example" \
   "$BUNDLE/vendor/etc/nikel-hps/nikel-hps.conf.example"
cp "$SCRIPT_DIR/test-hps-device.sh" "$BUNDLE/test/test-hps-device.sh"
chmod +x "$BUNDLE/test/test-hps-device.sh"

DATE=$(date +%Y-%m-%d)
tar -czf "$BUNDLE/source/nikel-hps-src-$DATE.tar.gz" \
    -C "$SCRIPT_DIR/.." hps

echo
echo "build-hps: artifacts"
ls -l "$BUNDLE/vendor/bin/nikel-hps"
file "$BUNDLE/vendor/bin/nikel-hps"
readelf -h "$BUNDLE/vendor/bin/nikel-hps" | sed -n '1,12p'
readelf -l "$BUNDLE/vendor/bin/nikel-hps" | grep -E 'INTERP|LOAD' || true

echo
echo "build-hps: done; bundle at $BUNDLE"
