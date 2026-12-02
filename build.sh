#!/bin/bash
# Build the nikel first-stage GKI 6.6 images.
#
#   out/boot-ramlog.img      stable hybrid DTB, persistent pstore log
#   out/boot-ramlog-mmc.img  same + corrected MSDC0 clock bindings
set -e
ROOT="$(cd "$(dirname "$0")" && pwd)"
# Standalone checkout: the clang prebuilt is not part of this tree.
TOOLCHAIN="${TOOLCHAIN:-$HOME/toolchain/clang-prebuilt/clang-r510928/bin}"
export PATH="$TOOLCHAIN:$PATH"
CC="clang --target=aarch64-linux-gnu -Os -ffreestanding -fno-stack-protector -fno-builtin -nostdlib -static -Wl,-e,_start"

cd "$ROOT"
mkdir -p out

# Keep the kernel tree's copy of the defconfig in sync (this bit us once: the
# tree copy had silently lost all MMC options).
cp device/nikel/nikel_defconfig gki/arch/arm64/configs/nikel_defconfig

make -C gki O="$ROOT/out-tiny" ARCH=arm64 LLVM=1 LLVM_IAS=1 nikel_defconfig
make -C gki O="$ROOT/out-tiny" ARCH=arm64 LLVM=1 LLVM_IAS=1 -j"$(nproc)" Image.gz

# device modules live in the ramdisk (this device has no vendor partition)
make -C gki O="$ROOT/out-tiny" ARCH=arm64 LLVM=1 LLVM_IAS=1 -j"$(nproc)" modules
make -C gki O="$ROOT/out-tiny" ARCH=arm64 LLVM=1 LLVM_IAS=1 \
	M="$ROOT/device/nikel/kmod" modules

# probe initramfs
mkdir -p device/nikel/initramfs-probe/dev device/nikel/initramfs-probe/proc \
	device/nikel/initramfs-probe/sys device/nikel/initramfs-probe/lib/modules
cp device/nikel/kmod/nikel_vproc.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_touch.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_charger.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_alsps.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_keypad.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_pwrkey.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_leds.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_flashlight.ko device/nikel/initramfs-probe/lib/modules/
cp device/nikel/kmod/nikel_vibrator.ko device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/iio/imu/bmi160/bmi160_core.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/iio/imu/bmi160/bmi160_i2c.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/iio/pressure/bmp280.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/iio/pressure/bmp280-i2c.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/iio/magnetometer/yamaha-yas530.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/power/supply/cw2015_battery.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/phy/mediatek/phy-mtk-tphy.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/usb/mtu3/mtu3.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/soc/mediatek/mtk-pmic-wrap.ko \
	device/nikel/initramfs-probe/lib/modules/
cp out-tiny/drivers/regulator/mt6351-usb.ko \
	device/nikel/initramfs-probe/lib/modules/

# GSI vendor tree: all vendor drivers/HALs/firmware/VINTF live in the ramdisk
rm -rf device/nikel/initramfs-probe/vendor-ramdisk
cp -a device/nikel/vendor-ramdisk device/nikel/initramfs-probe/vendor-ramdisk
cp device/nikel/initramfs-probe/lib/modules/*.ko \
	device/nikel/initramfs-probe/vendor-ramdisk/lib/modules/

$CC -o device/nikel/initramfs-probe/init device/nikel/init-probe.c
# init refuses rc files that are group/other writable or not owned by root
# ("Skipping insecure file"), so normalise the initramfs ownership/modes.
chmod -R go-w device/nikel/initramfs-probe device/nikel/vendor-ramdisk
(cd device/nikel/initramfs-probe && find . -print | cpio -o -H newc --owner=0:0 2>/dev/null \
	| gzip -9 > ../ramdisk-probe.cpio.gz)

# DTBs
dtc -I dts -O dtb -o device/nikel/live-hybrid.dtb device/nikel/live-hybrid.dts
dtc -I dts -O dtb -o device/nikel/live-hybrid-mmc.dtb device/nikel/live-hybrid-mmc.dts

python3 device/nikel/pack_boot.py \
	out-tiny/arch/arm64/boot/Image.gz \
	device/nikel/live-hybrid.dtb \
	out/boot-ramlog.img \
	device/nikel/ramdisk-probe.cpio.gz

python3 device/nikel/pack_boot.py \
	out-tiny/arch/arm64/boot/Image.gz \
	device/nikel/live-hybrid-mmc.dtb \
	out/boot-ramlog-mmc.img \
	device/nikel/ramdisk-probe.cpio.gz

ls -l out/boot-ramlog.img out/boot-ramlog-mmc.img
