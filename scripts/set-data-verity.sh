#!/bin/bash
# Enable the ext4 read-only-compatible "verity" feature on /data (p29) without
# reformatting.  Required for fs-verity / trusted ART APEX data.
#
# The ext4 superblock starts at byte 1024; s_feature_ro_compat is at +0x64
# (byte 1124, little endian).  RO_COMPAT_VERITY = 0x8000.
# The script backs up the first 64 KiB, ORs the bit into the existing value
# (preserving large_file/huge_file/uninit_bg/dir_nlink/extra_isize/...), and
# writes only those 4 bytes.
set -u
HOST_TMP="${TMPDIR:-/tmp}/nikel-verity"
mkdir -p "$HOST_TMP"
PART=/dev/block/mmcblk0p29
OFF=1124

echo "waiting for TWRP..."
for i in $(seq 1 1800); do
  st=$(adb get-state 2>/dev/null || true)
  [ "$st" = "recovery" ] && break
  sleep 1
done
st=$(adb get-state 2>/dev/null || true)
[ "$st" = "recovery" ] || { echo "TWRP not detected"; exit 1; }

echo "backing up the first 64 KiB of p29"
adb shell "dd if=$PART bs=4096 count=16 of=/tmp/data-sb.bin 2>/dev/null"
adb pull /tmp/data-sb.bin "$HOST_TMP/data-sb-backup.bin" >/dev/null 2>&1
[ -s "$HOST_TMP/data-sb-backup.bin" ] || { echo "backup failed"; exit 1; }

python3 - "$HOST_TMP/data-sb-backup.bin" "$HOST_TMP/sb-fix.bin" "$OFF" <<'PY'
import sys
backup, out, off = sys.argv[1], sys.argv[2], int(sys.argv[3])
b = open(backup, 'rb').read()
ro = int.from_bytes(b[off:off+4], 'little')
new = ro | 0x8000
open(out, 'wb').write(new.to_bytes(4, 'little'))
print(f"ro_compat {ro:#x} -> {new:#x}")
PY

adb push "$HOST_TMP/sb-fix.bin" /tmp/sb-fix.bin >/dev/null 2>&1
adb shell "dd if=/tmp/sb-fix.bin of=$PART bs=1 seek=$OFF conv=notrunc 2>/dev/null; sync"
echo -n "now: "
adb shell "dd if=$PART bs=1 skip=$OFF count=4 2>/dev/null | od -x"
echo "done; back up at $HOST_TMP/data-sb-backup.bin"
