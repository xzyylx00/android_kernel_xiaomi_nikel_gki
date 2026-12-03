#!/bin/sh
# Host-side test for the IIO reader and unit conversions.
# Builds a small x86_64 executable with a fake sysfs tree; no device needed.
set -eu

SCRIPT_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
SRC_DIR=$(CDPATH= cd -- "$SCRIPT_DIR/.." && pwd)
CXX=${CXX:-c++}
OUT=${TMPDIR:-/tmp}/nikel-iio-sensor-test

"$CXX" -std=c++17 -O2 -Wall -Wextra \
    -I"$SRC_DIR/src" -I"$SCRIPT_DIR/host-shim" \
    "$SCRIPT_DIR/iio_sensor_test.cpp" "$SRC_DIR/src/IioSensor.cpp" \
    -o "$OUT"

"$OUT"
