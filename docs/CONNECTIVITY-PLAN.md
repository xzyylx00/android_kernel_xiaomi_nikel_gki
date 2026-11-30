# Connectivity plan — modem, Wi-Fi, Bluetooth

**Status: implementation in progress. CONNSYS power-on works (chip ID
0x0279), the BTIF transport is ported (IRQs 31/32/33), and the WMT/STP stack
loads with `/dev/stpbt`.  The first BT open reaches WMT `hw_check`, which
times out waiting for the REG_EVT over STP/BTIF; the BTIF data path is the
current debugging frontier.  WLAN is after that.**

Scope: cellular modem, Wi-Fi and Bluetooth on the MT6797 Redmi Note 4, under
the existing constraints (GKI 6.6 with no KMI changes, stock GSI mounted
read-only, vendor code only as DT + modules in the boot ramdisk and HALs in
`/vendor`).

## 1. What the hardware and sources provide

### Hardware / DT

| Block | DT node | State in our DT |
|---|---|---|
| Connectivity subsystem (MT6631 combo) | `consys@18070000` | **missing** from `live-hybrid-mmc.dts` |
| Wi-Fi | `wifi@180f0000` | **missing** |
| Bluetooth HCI | `btif@1100c000`, `btif_tx@11000a00`, `btif_rx@11000a80` | present (no driver) |
| Modem CCIF | `md_ccif0/1`, `ap_ccif0/1`, `md2md_*`, `ap2c2k_ccif` | present (no driver) |
| Modem CLDMA | `mdcldma@10014000`, `md_cldma@1021a000`, `ap_cldma@10219000` | present (no driver) |

Modem partitions (from the device): `md1img` (24 MiB), `md1dsp` (4 MiB),
`md1arm7` (3 MiB), `md3img` (5 MiB), `nvram` (5 MiB). The firmware for the
combo chip and the modem DSP is all present on the phone.

### Stock ROM assets (official V10.2.2.0.MBFCN, Android 6.0.1, SDK 23)

The official ROM backup is a split, uncompressed tar of the stock `/system`
(arm64 userspace, 32-bit and 64-bit libraries). Relevant assets:

- **Firmware** — `/system/etc/firmware/`:
  - `WIFI_RAM_CODE_6797` (390 KiB), `WMT_SOC.cfg`, `ROMv3_patch_1_0_hdr.bin`,
    `ROMv3_patch_1_1_hdr.bin` (connectivity/BT ROM patches),
  - `mt6631/mt6631_fm_*` (FM), `modem_1_ulwctg_n.img` (15.9 MiB),
    `modem_3_3g_n.img` (4.1 MiB), `dsp_1_ulwctg_n.bin`, `MNL.bin` (GNSS),
    `ANT_RAM_CODE_CONN_V1.BIN` (ANT+).
- **Vendor userspace (reference, Android 6 ABI)** — 64-bit unless noted:
  `libwifi-service.so` (legacy `init_wifi_hal_func_table`), `wpa_supplicant`
  and `hostapd` binaries, `libbluetooth_mtk*.so`, `libbt-vendor.so` +
  `bluetooth.default.so` (32-bit legacy HAL), `mtkrild`,
  `librilmtk.so`, `libccci_util.so`, `libreference-ril.so`.

These binaries are Android 6-era: the Android 15 framework services use
AIDL/HIDL HALs, not the legacy `hw_get_module()` modules. They are useful
as **firmware sources and behaviour references**, not as drop-in HALs.
The firmware and blobs are extracted locally and are never committed.

### Kernel sources

- **3.18 ECCCI** (modem): 44 files, ~23k LOC (`drivers/misc/mediatek/eccci`).
- **3.18 connectivity**: `wlan` 13 MiB, `common` (WMT/STP) 2.6 MiB,
  `gps`, `ant`.
- **GKI 6.6**: no WMT/consys, no CCCI/CLDMA. `btmtk` only covers USB/SDIO
  variants of other chips; `mt76` does not support MT6631.

## 2. Feasibility

| Item | Kernel | Userspace | Verdict |
|---|---|---|---|
| **Bluetooth** | WMT/STP + BTIF port (~shared with Wi-Fi), firmware now available | Android 15 AIDL BT HAL; BT stack itself is in the GSI's Bluetooth APEX. Wrap HCI over `/dev/stpbt` in a small AIDL HAL (or reuse the vendor `bt_vendor` interface in a 32/64-bit HAL process) | **Large but possible**; the best first connectivity target |
| **Wi-Fi** | WMT/STP + `wlan` gen4 port (13 MiB driver, heavy 3.18→6.6 and cfg80211 drift) | GSI has `wificond` but **no `wpa_supplicant`/`hostapd`**; needs an AOSP 15 supplicant build + AIDL Wi-Fi HAL; stock binaries use the old socket protocol | **Very large, high risk**; not recommended now |
| **Modem** | ECCCI + CLDMA + SMI + MD boot/exception port (~23k LOC, plus MD firmware handshake) | Android 15 AIDL radio HAL; stock RIL is a proprietary Android 6 socket RIL with no public AIDL adaptation; GSI has no `rild` | **Very large and RIL-blocked**; not recommended |
| GNSS / FM | MNL/ANT and FM patches available | Vendor HALs are legacy | Out of scope |

Note: the GSI does include 32-bit libraries, so a 32-bit vendor HAL process is
technically possible, but it must implement the Android 15 HAL interface and
link against 15's 32-bit AOSP libraries — the Android 6 legacy HALs cannot be
loaded as-is.

## 3. Proposed order (if approved)

0. Add `scripts/extract-stock-assets.sh` that pulls only the firmware (and
   optionally the reference libraries) out of the official ROM into an
   untracked directory. No blobs in git.
1. **Bluetooth** (first, because it shares the WMT/BTIF stack with Wi-Fi and
   has the smallest userspace surface):
   - DT: add the `consys` node (from the stock DTS) and keep BTIF.
   - Port WMT/STP + BTIF as modules; load the BT ROM patch and
     `WMT_SOC.cfg` from `/vendor/firmware`; bring up `/dev/stpbt`.
   - Implement the Android 15 AIDL Bluetooth HAL (over stpbt or the vendor
     `bt_vendor` interface) and declare it in the VINTF manifest.
   - Verify: `service check android.hardware.bluetooth.IBluetoothHci/default`,
     `dumpsys bluetooth_manager`, enable, scan, pair.
2. **Wi-Fi** (only if Bluetooth works):
   - DT: add `wifi@180f0000`; port `wlan` gen4 with WMT/STP and the
     `WIFI_RAM_CODE_6797` firmware.
   - Build AOSP 15 `wpa_supplicant`/`hostapd` for `/vendor`, implement the
     AIDL Wi-Fi HAL, add the supplicant interface.
   - Verify: `cmd wifi status`, scan, connect, `dumpsys wifi`.
3. **Modem** (only if a vendor RIL adaptation becomes available):
   - Port ECCCI/CLDMA; load MD images; then the radio HAL problem remains.
   - Until then, document cellular as unsupported.

Fallback if the MT6631 driver port is not acceptable: a USB Wi-Fi/BT dongle
supported by GKI (`mac80211`/`ath`/`rtl8xxxu` + `btusb`) with the AOSP AIDL
HALs. That changes the hardware, so it is only mentioned as an alternative.

## 4. Effort and risks

- Kernel API drift 3.18 → 6.6 in WMT/STP, HIF and cfg80211 is the main risk;
  the vendor drivers are large and not upstream-quality.
- Firmware/licensing: extract locally from the official ROM, never commit.
- HAL builds need the NDK (not installed here); 32-bit targets may be needed
  for some vendor interfaces.
- SELinux stays permissive (no vendor policy).
- BT and Wi-Fi share the connectivity subsystem; doing BT first keeps the
  risky part (WLAN data path) out of the first milestone.

## 5. Verification commands (once implemented)

```sh
ls -l /dev/stpbt /sys/class/bluetooth
service check android.hardware.bluetooth.IBluetoothHci/default
dumpsys bluetooth_manager
cmd wifi status
dumpsys wifi
dumpsys telephony.registry   # modem only
getprop gsm.sim.state        # modem only
```
