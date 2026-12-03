#!/bin/sh
# Copy a built nikel-hps bundle into the boot-ramdisk vendor tree.
#
# This is a host-side file copy only.  It does not pack or flash an image.
# After running it, rebuild/pack the boot image as usual.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$SCRIPT_DIR/../../../.." && pwd)
BUNDLE=${1:-"${NIKEL_HPS_BUILD:-$ROOT/build-gpu/hps}/bundle"}
DEST="$ROOT/device/nikel/vendor-ramdisk"

if [ ! -x "$BUNDLE/vendor/bin/nikel-hps" ]; then
    echo "install-vendor-ramdisk: no bundle at $BUNDLE" >&2
    echo "run ./build-hps.sh first" >&2
    exit 1
fi

install -D -m 0755 "$BUNDLE/vendor/bin/nikel-hps" \
    "$DEST/bin/nikel-hps"
install -D -m 0644 "$BUNDLE/vendor/etc/init/nikel-hps.rc" \
    "$DEST/etc/init/nikel-hps.rc"
install -D -m 0644 \
    "$BUNDLE/vendor/etc/nikel-hps/nikel-hps.conf" \
    "$DEST/etc/nikel-hps/nikel-hps.conf"
install -D -m 0644 \
    "$BUNDLE/vendor/etc/nikel-hps/nikel-hps.conf.example" \
    "$DEST/etc/nikel-hps/nikel-hps.conf.example"

echo "installed:"
ls -l "$DEST/bin/nikel-hps" \
      "$DEST/etc/init/nikel-hps.rc" \
      "$DEST/etc/nikel-hps/nikel-hps.conf" \
      "$DEST/etc/nikel-hps/nikel-hps.conf.example"
