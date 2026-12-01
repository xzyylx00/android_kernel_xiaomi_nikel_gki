# nikel CPU DVFS port plan — 2026-12-01

Status: **designed, not yet implemented.** This records why the CPU runs at
~180–600 MHz under mainline 6.6 and the exact vendor reference needed to fix
it. The vendor 3.18.22 tree is at `/home/user/nikel`.

## Problem

Mainline 6.6 has no MT6797 CPU DVFS:

- `CONFIG_CPUFREQ` is off; no OPP tables in the device tree.
- The CPU cluster clocks/PLLs are not modelled by `clk-mt6797.c`.
- `apll1`/`apll2` are the **audio** PLLs (their children are `aud_1`/`aud_2`),
  so changing them does not change CPU speed. (A runtime test raised both to
  400 MHz with zero effect on a pinned CPU benchmark; they were restored to
  180.6336/196.608 MHz.)
- Stock ran 325 MHz–1.391/1.846/2.2 GHz (LL/L/B) with a DA9214-controlled
  VPROC rail.

Measured (100M-iteration integer loop, pinned). The earlier "180 MHz" claim
was wrong: it came from `apll1/apll2`, which are audio PLLs. The real CPU
ARMPLLs decode to:

| core | benchmark | approx clock | PLL |
|------|-----------|--------------|-----|
| 0 (LL) | 1.456 s | ~897 MHz | ARMPLL0 CON1 0xc1114000 (VCO 1794, pos÷2) |
| 4 (L)  | 1.024 s | ~1274 MHz | ARMPLL1 CON1 0x400c4000 (VCO 1274, pos÷1) |
| 8 (B)  | 2.893 s | ~450 MHz | idvfs path (armpll_addr = NULL) |

So the A53 clusters are ~0.9–1.3 GHz (≈1.5–2× below stock max), and the A72
cluster is underclocked because idvfs is off. The clusters are **not** 8× slow.

Separately, the softpipe UI is slow because Mesa softpipe uses a TGSI
**interpreter** (~1 MPix/s here), not because of the CPU. A JIT renderer
(LLVM llvmpipe, or SwiftShader/ANGLE) is the real renderer fix; DVFS is a
modest ~1.5× and the A72/idvfs work.


## Tri-cluster topology (corrected)

- **LL**: 4× Cortex-A53, max 1.391 GHz — `ARMCAXPLL0`
- **L**: 4× Cortex-A53, max 1.846 GHz — `ARMCAXPLL1`
- **B**: 2× Cortex-A72, max 2.2 GHz — separate/idvfs path (`armpll_addr = NULL`)
- **CCI**: `ARMCAXPLL2`

## Vendor CPU PLL register map

The CPU PLLs live in the **ARMPLL** block at `0x1001A000` (vendor accessors
`mt6797_0x1001AXXX_reg_read/write`), not in APMIXED's public PLL list.

```
ARMCAXPLL0_CON0/1/2  0x200/0x204/0x208   (LL)
ARMCAXPLL1_CON0/1/2  0x210/0x214/0x218   (L)
ARMCAXPLL2_CON0/1/2  0x220/0x224/0x228   (CCI)
ARMCAXPLL3_CON0/1/2  0x230/0x234/0x238
ARMPLLDIV_MUXSEL     0x270
ARMPLLDIV_CKDIV      0x274
```

`p->armpll_addr` = CON1 of the cluster (LL→0x204, L→0x214, CCI→0x224; B uses
the idvfs/B path). Frequency programming = DDS/POSDIV write to CON1
(`adjust_armpll_dds`) then mux switch via `ARMPLLDIV_MUXSEL`
(`set_cur_freq`, `TOP_CKMUXSEL_ARMPLL`).

## OPP tables (vendor "FY" variant, KHz)

LL (max 1.391 GHz):
1391, 1339, 1287, 1222, 1118, 1092, 949, 897, 806, 715, 624, 559, 481, 416, 338, 221

L (max 1.846 GHz):
1846, 1781, 1703, 1625, 1495, 1417, 1274, 1209, 1092, 949, 832, 741, 650, 559, 468, 325

B (max ~2.2 GHz, FY0119 / FY1221 tables): 2314…338 / 2145…338.
Voltages are PTP/EEM-adjusted in the vendor tree; fixed-OPP bring-up should
start below max (e.g. LL 1.0 GHz, L 1.2 GHz, B 1.4 GHz) at the vendor voltage
for that OPP.

## VPROC regulator (DA9214)

- Chip: **Dialog DA9214**, I²C **bus 6**, address **0x68** (`0xD0` write).
- Vendor node: `&i2c6 { vproc_buck@68 { compatible = "mediatek,vproc_buck"; } }`.
- Vendor API: `da9214_vosel_buck_a()` / `da9214_vosel_buck_b()` in
  `drivers/misc/mediatek/power/mt6797/da9214.c`.
- Mainline already carries `drivers/regulator/da9211-regulator.c`, which
  supports `dlg,da9214`.
- **The mainline DTS already has `vproc_buck@68` under `i2c@1100e000`
  (vendor i2c6), but with compatible `mediatek,vproc_buck`, which no mainline
  driver matches.** So the regulator half is mostly a DT/config fix:
  use `dlg,da9214` + a `regulators { BUCKA/BUCKB { ... } }` child and enable
  `CONFIG_REGULATOR_DA9211`.

Vendor i2c mapping confirmed: i2c6 → `i2c@1100e000` (VPROC), i2c7 →
`i2c@11010000` (GPU buck, already wired).

## Vendor reference files

- `base/power/mt6797/mt_cpufreq.c` — OPP tables, `set_cur_freq`,
  `adjust_armpll_dds`, `_mt_cpufreq_set`, `opp_tbl_method_{LL,L,B,CCI}_e1/e2`.
- `base/power/mt6797/mt_cpufreq_hybrid.c` — MCUPM/hybrid DVFS.
- `base/power/ppm_v1/src/mach/mt6797/mt_ppm_power_state.c` — PPM/HPS.
- `power/mt6797/da9214.c` / `da9214.h` — VPROC regulator.
- `arch/arm64/boot/dts/nikel.dts`, `nikel/cust_i2c.dtsi` — DT wiring.

## Staged plan

1. **DA9214 regulator bring-up** (low risk): fix the `vproc_buck@68`
   compatible, add regulator constraints, enable `CONFIG_REGULATOR_DA9211`,
   confirm VPROC reads/sets sanity. Prerequisite for any frequency change.
2. **Fixed-OPP bring-up**: a small platform driver that, at probe, sets a safe
   fixed OPP per cluster using the ARMPLL DDS/POSIDV + MUXSEL sequence and the
   matching DA9214 voltage. No PPM/HPS. Expected ~20–40 FPS for the softpipe UI
   and a usable Android stage.
3. **Full DVFS**: port `mt_cpufreq`/OPP + PPM/HPS (or a simplified mainline
   cpufreq-dt backed by the ARMPLL driver) for real per-cluster scaling.

## Runtime findings on the running GKI image (2026-12-01)

The running system already exposes the tools needed to probe without flashing:
`/dev/i2c-*`, `i2cget/i2cset/i2cdetect`, `devmem`, `/dev/mem`.

Bus mapping (mainline numbers, not vendor):
- `1-0060` = `vgpu_buck` (FAN53555, GPU)
- `2-0068` = `vproc_buck` (DA9214) — DTS `i2c@1100e000`, i.e. `/dev/i2c-2`
- `6-0068` is a *sensor* (bmi160), not VPROC

ARMPLL state read via devmem (base 0x1001A000):
```
CON0/1/2 LL : 0xf0000101 0xc1114000 0x00114000
CON0/1/2 L  : 0xf0000101 0x400c4000 0x000c4000
CON0/1/2 2  : 0xf0000101 0xc10c1d89 0x000c4000
MUXSEL 0x270: 0x00000055
CKDIV  0x274: 0x00000008
```
So the PLLs are alive and readable; the DDS/POSDIV fields in CON1 can be
recomputed for a target frequency.

**DA9214 caveat:** `i2cdetect` shows `0x68` on bus 2, but `i2cget/i2cdump`
return `0x00` for every register, and the vendor driver uses a
`da9214_gpio_default` pinctrl (gpio61). The buck is likely in GPIO/VSEL mode
(and `g_vproc_vsel_gpio_number` in `da9214.c` implies GPIO voltage select),
so the vendor mode/pinctrl setup must be ported before I2C voltage control is
possible. Do this before any ARMPLL frequency change.

## Decoded DA9214 access + ARMPLL math (2026-12-01)

DA9214 (vendor `da9214.c`) uses a **paged** register protocol, not the generic
da9211 map:
- Reg `0x00` bit7 = page-revert; then write `0x00 = 0x82` to select page 2
  (sequence: `0x80`, then `0x82`).
- BUCKA vsel is written at **`0xD7`**, BUCKB at **`0xD9`** (not `0x01/0x03`).
- vsel = `(Vout_mV - 300) / 10`, range 0x00–0x7F (0.3–1.57 V). The vendor only
  *writes* these; read-back is unreliable on this board (`i2cget` returns 0,
  some regs NAK even though writes ACK).
- I2C: vendor uses high-speed push-pull @3.4 MHz; the mainline bus is 400 kHz
  push-pull. Writes ACK at 400 kHz; reads do not return real data.
- gpio61 (`da9214_gpio_default`) is an output-low control/VSEL pin.

ARMPLL fixed-OPP math (vendor `set_cur_freq`/`adjust_armpll_dds`):
```
VCO    = target_khz * pos_div * clk_div
dds    = ((VCO_khz/1000) << 14) / 26          # 21-bit
shift  = pos_div==1 ? 0 : pos_div==2 ? 1 : pos_div==4 ? 2 : 0
CON1   = (reg & ~(7<<24) & ~0x1FFFFF) | (shift<<24) | dds | BIT(31)
mux    : CLK_MISC_CFG_0 = TOPCKGEN_BASE + 0x104, [5:4]=0 ARMPLL / 3 MAINPLL
```
Example LL 624 MHz (pos=2, clk=1): VCO=1248 MHz, dds=0xC0000,
CON1 = `0xC10C0000` (current LL CON1 is `0xC1114000` = ~897 MHz at pos=2).

Caveats for the driver: confirm the CKDIV (`0x274`) contribution to the final
CPU clock and the exact TOPCKGEN_BASE for this SoC before writing CON1; a wrong
divider can double the frequency. This is why the first driver image should log
opened/read registers and apply nothing by default (`apply=0`).

## Testing / risk

- Every stage needs a rebuilt GKI boot image and a TWRP flash
  (`commit/scripts/flash-boot.sh`); `boot-ramlog-mmc-v249.img` stays the
  recovery image.
- Raising frequency without matching VPROC voltage can hang; bring up DA9214
  and verify voltage before touching the PLLs.
- The leftover `nikel-diag.sh` oneshot can wedge at 100% CPU; stop it with
  `stop nikel_diag` while benchmarking.
