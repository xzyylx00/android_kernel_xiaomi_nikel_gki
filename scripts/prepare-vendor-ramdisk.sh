#!/bin/bash
# prepare-vendor-ramdisk.sh - populate the binary inputs that are not
# committed, so ./build.sh can produce the boot image.
#
#   1. AOSP emulator vendor HALs and their shared libraries
#      (Apache-2.0) -> device/nikel/vendor-ramdisk/{bin/hw,lib64}
#   2. the SELinux precompiled policy, compiled from the GSI platform CIL
#      with the host secilc -> device/nikel/vendor-ramdisk/etc/selinux
#
# Inputs (environment):
#   ANDROID_SDK_ROOT  default ~/Android/Sdk
#   GSI_IMG           default ./lineage-22.2-20250621-UNOFFICIAL-gsi_arm64_vN.img
#
# Only the files listed below are taken from third-party images; no vendor
# blob and no Google/LineageOS image is redistributed by this tree.
set -euo pipefail

HERE=$(cd "$(dirname "$0")/.." && pwd)
VR="$HERE/device/nikel/vendor-ramdisk"
SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/Android/Sdk}}"
EMU_VENDOR="$SDK/system-images/android-35/default/arm64-v8a/vendor.img"
GSI="${GSI_IMG:-$HERE/lineage-22.2-20250621-UNOFFICIAL-gsi_arm64_vN.img}"

for t in dd secilc; do
	command -v "$t" >/dev/null || { echo "error: $t not found" >&2; exit 1; }
done
DEBUGFS=$(command -v debugfs || true)
[ -n "$DEBUGFS" ] || DEBUGFS=/sbin/debugfs
[ -x "$DEBUGFS" ] || { echo "error: debugfs not found (e2fsprogs)" >&2; exit 1; }

TMP=$(mktemp -d /tmp/nikel-prepare.XXXXXX)
trap 'rm -rf "$TMP"' EXIT

# ---------------------------------------------------------------- HALs ----
HAL_BINS="
android.hardware.gatekeeper@1.0-service.software
android.hardware.bluetooth-service.default
android.hardware.security.keymint-service
android.hardware.health-service.example
android.hardware.power-service.example
android.hardware.power.stats-service.example
android.hardware.vibrator-service.example
android.hardware.dumpstate-service.example
"

HAL_LIBS="
android.hardware.common.fmq-V1-ndk.so
android.hardware.bluetooth-V1-ndk.so
android.hardware.common-V2-ndk.so
android.hardware.dumpstate-V1-ndk.so
android.hardware.gatekeeper@1.0.so
android.hardware.health-V3-ndk.so
android.hardware.keymaster-V4-ndk.so
android.hardware.power.stats-V2-ndk.so
android.hardware.power-V5-ndk.so
android.hardware.security.keymint-V1-ndk.so
android.hardware.security.keymint-V3-ndk.so
android.hardware.security.rkp-V3-ndk.so
android.hardware.security.secureclock-V1-ndk.so
android.hardware.security.sharedsecret-V1-ndk.so
android.hardware.vibrator-V2-ndk.so
lib_android_keymaster_keymint_utils.so
libbase.so
libcppbor.so
libcppcose_rkp.so
libcrypto.so
libc++.so
libcutils.so
libdumpstateutil.so
libfmq.so
libgatekeeper.so
libhardware.so
libhidlbase.so
libkeymaster_messages.so
libkeymaster_portable.so
libkeymint.so
libpng.so
libprocessgroup.so
libpuresoftkeymasterdevice.so
libsoft_attestation_cert.so
libutils.so
libz.so
"

[ -f "$EMU_VENDOR" ] || { echo "error: emulator vendor image not found: $EMU_VENDOR" >&2; exit 1; }

EMU_EXT4="$TMP/vendor.ext4"
if [ "$(dd if="$EMU_VENDOR" bs=1 skip=512 count=8 status=none 2>/dev/null)" = "EFI PART" ]; then
	# GPT disk image: the vendor filesystem starts at sector 2048
	dd if="$EMU_VENDOR" of="$EMU_EXT4" bs=512 skip=2048 count=204800 status=none
else
	cp "$EMU_VENDOR" "$EMU_EXT4"
fi

mkdir -p "$VR/bin/hw" "$VR/lib64"
for f in $HAL_BINS; do
	"$DEBUGFS" -R "dump /bin/hw/$f $VR/bin/hw/$f" "$EMU_EXT4" >/dev/null 2>&1
	chmod 755 "$VR/bin/hw/$f"
done
for f in $HAL_LIBS; do
	"$DEBUGFS" -R "dump /lib64/$f $VR/lib64/$f" "$EMU_EXT4" >/dev/null 2>&1
	chmod 644 "$VR/lib64/$f"
done
echo "HALs: $(echo $HAL_BINS | wc -w) binaries, $(echo $HAL_LIBS | wc -w) libraries"

# ------------------------------------------------------------- SELinux ----
[ -f "$GSI" ] || { echo "error: GSI image not found: $GSI" >&2; exit 1; }

mkdir -p "$TMP/sepol" "$VR/etc/selinux"
dump_gsi() {
	"$DEBUGFS" -R "dump $1 $2" "$GSI" >/dev/null 2>&1 || {
		echo "error: $1 not found in $GSI" >&2; exit 1; }
}

dump_gsi /system/etc/selinux/plat_sepolicy.cil \
	 "$TMP/sepol/plat_sepolicy.cil"
dump_gsi /system/etc/selinux/mapping/202404.cil \
	 "$TMP/sepol/202404.cil"
dump_gsi /system/system_ext/etc/selinux/system_ext_sepolicy.cil \
	 "$TMP/sepol/system_ext_sepolicy.cil"
dump_gsi /system/system_ext/etc/selinux/mapping/202404.cil \
	 "$TMP/sepol/system_ext_202404.cil"
dump_gsi /system/product/etc/selinux/product_sepolicy.cil \
	 "$TMP/sepol/product_sepolicy.cil"
dump_gsi /system/product/etc/selinux/mapping/202404.cil \
	 "$TMP/sepol/product_202404.cil"

(
	cd "$TMP/sepol"
	secilc plat_sepolicy.cil -m -M true -G -N -c 30 \
		202404.cil \
		system_ext_sepolicy.cil system_ext_202404.cil \
		product_sepolicy.cil product_202404.cil \
		"$VR/etc/selinux/plat_pub_versioned.cil" \
		"$VR/etc/selinux/vendor_sepolicy.cil" \
		-o precompiled_sepolicy -f /dev/null
)
install -m 644 "$TMP/sepol/precompiled_sepolicy" \
	"$VR/etc/selinux/precompiled_sepolicy"

dump_gsi /system/etc/selinux/plat_sepolicy_and_mapping.sha256 \
	"$VR/etc/selinux/precompiled_sepolicy.plat_sepolicy_and_mapping.sha256"
dump_gsi /system/system_ext/etc/selinux/system_ext_sepolicy_and_mapping.sha256 \
	"$VR/etc/selinux/precompiled_sepolicy.system_ext_sepolicy_and_mapping.sha256"
dump_gsi /system/product/etc/selinux/product_sepolicy_and_mapping.sha256 \
	"$VR/etc/selinux/precompiled_sepolicy.product_sepolicy_and_mapping.sha256"
chmod 644 "$VR"/etc/selinux/precompiled_sepolicy.*

echo "SELinux: precompiled_sepolicy + 3 hashes"
echo "done: $VR"
