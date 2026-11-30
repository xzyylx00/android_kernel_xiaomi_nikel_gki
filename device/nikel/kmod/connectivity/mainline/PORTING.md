# Mainline MT6797 CONNSYS/STP/HCI sources (port material)

Imported from Linux 7.1.3 with the Gemini mainline BT-HCI patch series
(`ixoo/gemini-pda-mainline`).  These files are GPL-2.0-only and keep their
original SPDX headers.

## Layout

- `soc/mediatek/mt6797-consys.c` — CONSYS owner (rails, power-on, WMT
  negotiation, ROM patch, STP engine, BT attach API)
- `soc/mediatek/mt6797-*.h`, `wmt-full-stp*.h` — WMT/STP helpers
- `net/wireless/mediatek/mt6797/*.h` — Wi-Fi HIF/firmware headers the owner
  includes (types only for a Bluetooth bring-up)
- `include/linux/soc/mediatek/mt6797-bt.h` — `mt6797_consys_bt_attach()` and
  `mt6797_consys_bt_send()`
- `include/dt-bindings/power/mt6797-power.h`

The HCI driver itself (`drivers/bluetooth/btmt6797.c`) is kept in
`/home/user/mport/driver-src/` with the full mainline extraction; it is not
imported here yet because the Android BT stack does not use a kernel
`hci_dev` — a `/dev/stpbt` chardev shim over the attach API is the plan.

## Not built yet

These files are intentionally **not referenced by the kmod Makefile**, so the
current kernel build stays green.  To enable them:

1. The owner is DT-gated; a BT-only node uses
   `mediatek,bt-hci` + `mediatek,one-shot-wmt-negotiate` (and *not*
   `one-shot-bt-reset` / `one-shot-wmt-common-init`, which conflict with
   `bt-hci`).  The Wi-Fi probes stay off unless their flags are present.
2. Link-time Wi-Fi stubs are still required because the owner compiles the
   HIF calls unconditionally.  Provide `mt6797_hif_alloc/free/read32/
   start_submit/start_observe_ready/observe_tx_status/account_tx_status/
   query_capability/receive_packet` returning `-ENODEV`, plus the
   `mt6797_wifi_record_*` stubs.  `mt6797_mac_*` is under
   `CONFIG_MT6797_MAC80211` and can stay disabled.
3. `<linux/soc/mediatek/mtk-pm-domains.h>` does not exist in 6.6; the header
   lives at `drivers/pmdomain/mediatek/mtk-pm-domains.h`.  Adjust the include
   and verify `mtk_pm_domain_confirmed_off()` exists.
4. `CONFIG_MT6797_HIF_CORE` must stay off; the owner then logs and skips the
   WLAN firmware start.
5. Firmware: place the stock patches at
   `/vendor/firmware/mediatek/mt6797/` or extend the firmware search path;
   the owner pins the SHA-256 of `ROMv3_patch_1_0_hdr.bin`.

## Why

The vendor WMT stack brings the STP transport up from ROM firmware but a
completed ROM-patch transfer stalls the AP.  The mainline owner/patch/STP
implementation is the validated replacement.  See the repository `HANDOFF.md`
for the full history.
