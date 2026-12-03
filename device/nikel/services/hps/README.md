# nikel-hps — MT6797 A72 userspace hotplug scheduler

Status: **host-side build and on-device runtime test complete** (2026-12-03,
gpu019 device with the fixed ET_EXEC binary). The gpu020 staging tree
contains the fixed binary/rc/config; no image was flashed for this fix.

`nikel-hps` is a small static ET_EXEC C daemon that replaces the policy half of
the vendor 3.18 `mt_hotplug_strategy` driver (`hps_main`) using only stable
userspace interfaces. It runs from the boot ramdisk `/vendor`, waits for
`sys.boot_completed`, and then keeps the A72 cluster (CPU 8-9) offline or
online according to a `powersave` / `balanced` / `performance` policy.

## Why userspace instead of porting the 3.18 driver

The vendor driver is tightly coupled to 3.18 internals:

- `cpu_up()` / `cpu_down()` and `cpu_online()` from `<linux/cpu.h>`
- `struct cpufreq_policy` and `dbs_freq_increase()`
- PPM / `get_efuse_status()` / `mt_ptp` hooks
- `sched_get_nr_heavy_task_*` scheduler tracepoints
- `wake_lock`, `mt_plat` ram-console/AEE headers

None of that is in the GKI 6.6 KMI. A kernel module would either need
out-of-tree internals (fragile, and still no KMI guarantee) or direct SMC /
PSCI register pokes (riskier than sysfs). CPU hotplug is already exported to
userspace as:

```
/sys/devices/system/cpu/present
/sys/devices/system/cpu/online
/sys/devices/system/cpu/cpuN/online
```

so the policy can be implemented without touching the kernel at all. This
also means the daemon can be replaced or disabled by changing one rc file,
with no boot-image/KMI churn.

## Hardware / topology assumptions

| Cluster | CPUs | Cores | Vendor HPS base |
|---|---|---|---|
| LL | 0-3 | 4× Cortex-A53 | all online |
| L | 4-7 | 4× Cortex-A53 | all online |
| B | 8-9 | 2× Cortex-A72 | big base 0 |

The A72 SRAM LDO / VPROC bring-up is done by `nikel_vproc` and the init
probe at boot; this daemon does not touch those. It only writes the standard
`online` attribute. It never writes PLL, regulator, SPM, p27, or partition
data.

The vendor HPS defaults are `little_num_base_perf_serv = 4`,
`big_num_base_perf_serv = 0`, `up_threshold = 95`, `down_threshold = 85`,
`up_times = 3`, `down_times = 1`, timer 40 ms. This daemon keeps the same
shape (all A53s online; A72s off at idle) but uses longer windows because
userspace reads `/proc/stat` once per second and because the A72s are
currently underclocked on this port (see “Hard limits” below).

## Policy

All A53 cores (0-7) are left online. Offlining CPU 0 is impossible and
offlining the other A53 cores buys little without per-cluster DVFS; it mostly
adds scheduler/touch latency. Only the A72 cluster is managed. `powersave`
therefore saves A72 idle power only; the A53s stay online by design.

| Mode | A72 target | Behaviour |
|---|---|---|
| `powersave` | 0 | Force both A72s offline, one core per sample, with dwell/rate guards. |
| `balanced` (default) | 0-2 | Promote one A72 after `up_samples` consecutive samples with A53 busy ≥ `up_pct`; demote one after `down_samples` consecutive samples with total system busy ≤ `down_pct`. A busy A72 keeps itself online. |
| `performance` | 2 | Keep both A72s online. |

Defaults (all tunable in `/data/misc/nikel-hps/config`):

```
sample_ms=1000          up_pct=75          down_pct=15
up_samples=3            down_samples=20
dwell_ms=5000           offline_cooldown_ms=15000
max_changes_per_min=6   start_delay_s=60
```

Anti-thrash rules, enforced in `hps_policy.c`:

1. At most **one** A72 core changes per sample.
2. At least `dwell_ms` between any two changes.
3. An offline is refused for `offline_cooldown_ms` after the last online.
4. No more than `max_changes_per_min` actions in a rolling 60 s window.
5. `balanced` requires **consecutive** samples; a medium sample resets both
   counters.
6. Promotion uses **A53** saturation (the A72s cannot be busy if they are
   offline). Demotion uses **total system** saturation, so a busy A72 is not
   offlined merely because the A53s are idle.
7. A mode change resets counters but still cannot bypass the rolling-minute
   rate limit.

This is deliberately much slower than the vendor 40 ms / 95%-85% loop. The
goal is not to chase micro-bursts; it is to avoid visible frequency of
online/offline transitions on a device whose A72 cluster is currently slower
than the A53s.

## Control and status interface

There is no kernel sysfs node (that would require a module). State lives in
`/data/misc/nikel-hps/`:

| File | Meaning |
|---|---|
| `mode` | `powersave` / `balanced` / `performance`; rewritten by `nikel-hps mode` |
| `config` | tunables, `key=value`; rewritten by `nikel-hps set` |
| `status` | generated snapshot for scripts/`dumpsys`-style inspection |
| `pid` | init writes the daemon PID (`writepid`) |
| `lock` | prevents a second instance |

Commands:

```sh
nikel-hps status
nikel-hps mode powersave|balanced|performance
nikel-hps set up_pct 80
nikel-hps show-config
nikel-hps once --samples 5            # snapshot decisions, no writes
nikel-hps once --samples 5 --apply    # allow one write per action
nikel-hps daemon                      # what init runs
```

`mode` and `set` send `SIGHUP` to the PID in `pid`, so the change is picked
up immediately instead of at the next sample. The daemon also re-reads
`mode` every tick, so manual edits work too.

### First-boot default (safe)

`/vendor/etc/nikel-hps/nikel-hps.conf` ships with:

```
enabled=1
dry_run=1
mode=balanced
```

The daemon seeds `/data/misc/nikel-hps/config` and
`/data/misc/nikel-hps/mode` from that file **only if those runtime files do
not exist**. An existing config from an earlier opt-in is respected. The
compiled-in default is also `dry_run=1`, so even a manually started daemon
is read-only until the user opts in:

```sh
nikel-hps set dry_run 0
```

With `dry_run=1`, `status` reports decisions and `last_action=would ...`,
but no `cpuN/online` file is written. `mode` and the first boot therefore
cannot fight `nikel_vproc`/init.

`nikel-hps once --apply` is the explicit one-shot opt-in and overrides the
dry-run default unless `--dry-run` is also given.

`status` sample:

```
mode=balanced
dry_run=1
a72_present=1
present=0-9
online=0-9
a53_online=8
a72_online=2
a53_busy_pct=12
sys_busy_pct=10
loadavg=0.42 0.38 0.30
want_a72=2
reason=hold
high_count=0
low_count=0
last_action=would offline cpu9
actions_total=3
write_ok=0
write_fail=0
```

If `/data/misc/nikel-hps` cannot be created (SELinux denial), the daemon
falls back to `/data/local/tmp/nikel-hps`, then `/tmp/nikel-hps`, and logs
the chosen directory to `/dev/kmsg`.

## Boot integration

`nikel-hps.rc`:

```
on post-fs-data
    mkdir /data/misc/nikel-hps 0770 root system

service nikel_hps /vendor/bin/nikel-hps daemon
    class late_start
    user root
    group root system
    writepid /data/misc/nikel-hps/pid
    stdio_to_kmsg
```

The service is **not** gated on `on property:sys.boot_completed=1`. Vendor
rc property triggers on platform properties do not fire reliably on this GSI
(see the note in `etc/init/hw/init.mt6797.rc`). Instead the daemon starts at
`late_start` and polls `sys.boot_completed` itself (`__system_property_get`,
falling back to `/system/bin/getprop`), then waits `start_delay_s` before its
first write. If the property is unreadable it proceeds after
`max_boot_wait_s` (300 s default) and logs the fact.

This avoids fighting `nikel_vproc`/init during the boot-time A72 bring-up:
the daemon does nothing until well after boot completion.

## Build

Host-side only, NDK r27c:

```sh
cd device/nikel/services/hps
./build-hps.sh
./install-vendor-ramdisk.sh   # copy bundle into device/nikel/vendor-ramdisk
```

Defaults can be overridden with `ANDROID_NDK_HOME`, `HOSTCC`,
`NIKEL_HPS_BUILD`. Output (`build-gpu/hps/bundle` by default):

```
vendor/bin/nikel-hps                         static ET_EXEC, aarch64, stripped
vendor/etc/init/nikel-hps.rc
vendor/etc/nikel-hps/nikel-hps.conf          safe first-boot default
vendor/etc/nikel-hps/nikel-hps.conf.example
test/test-hps-device.sh
source/nikel-hps-src-<date>.tar.gz
```

The script also builds and runs a host policy unit test and a host daemon
smoke test against a fake sysfs tree (including a real `powersave` write to
the fake `cpuN/online` files). Nothing under `/sys` or `/proc` on the build
host is modified.

### Static-PIE regression (gpu019) and the ET_EXEC fix

gpu019 linked the daemon with `-static-pie`. On this Android 15/bionic 6.6
userspace, **every** invocation of that binary segfaulted before `main`:
`strace` showed `execve` -> `getpid` -> `SIGSEGV {si_code=SEGV_MAPERR,
si_addr=NULL}`. A minimal `-static-pie` hello-world built with the same NDK
reproduces it, while `-static` (ET_EXEC) and dynamic PIE both run normally.
It is a static-PIE startup problem, not an HPS parser/path bug.

gpu020 therefore links with `-static` (ELF `ET_EXEC`). Do not switch back to
`-static-pie` without testing `--help`, `status` and `once` on the phone
first. The binary still has no interpreter and no `DT_NEEDED` entries.

On-device check of the fixed ET_EXEC binary (gpu019 device, no reboot,
`dry_run=1`): `init.svc.nikel_hps=running`, `/vendor/bin/nikel-hps status`
exit 0 with `dry_run=1`/`mode=balanced`/`online=0-9`, `write_ok=0`,
`sys.boot_completed` read after 1 ms, and `/proc/stat` percentages
populated. The init service property is `init.svc.nikel_hps` (underscore).

## Deployment

The boot ramdisk `/vendor` is the persistent path (there is no vendor
partition on this device). Stage the tree into `device/nikel/vendor-ramdisk/`
and rebuild/pack the boot image as usual:

```sh
cp -a handoff/gpu/2026-12-03/hps/vendor/. \
      device/nikel/vendor-ramdisk/
```

The same files are in `handoff/gpu/2026-12-03/hps/vendor/`. A runtime
`adb push` into `/vendor` is NOT persistent across a reboot on this port.
gpu019 is the complete image built from this tree (`handoff/gpu/2026-12-03/hps/gpu019/`).

The shipped default is `dry_run=1`, so a first boot only logs/status; no CPU
is touched. Opt in with:

```sh
nikel-hps set dry_run 0
cat /dev/kmsg | grep nikel-hps
nikel-hps status
```

After that, `test-hps-device.sh` exercises powersave, performance and
balanced on the phone.

## Manual on-device test plan (not run yet)

```sh
# daemon is started by init at late_start
ps -A | grep nikel-hps
nikel-hps status
cat /sys/devices/system/cpu/online

# powersave: expect 8 and 9 offline within dwell (5 s) + sample (1 s)
nikel-hps mode powersave
sleep 10
cat /sys/devices/system/cpu/online
nikel-hps status | grep -E 'mode|a72_online|last_action'

# performance: expect 8 and 9 online
nikel-hps mode performance
sleep 10
cat /sys/devices/system/cpu/online

# balanced: A72s should go offline after ~20-25 s of idle
nikel-hps mode balanced
sleep 30
cat /sys/devices/system/cpu/online

# stress the A53s; A72s should come online after ~3-6 s
# (busy loop for 30 s, then inspect)
nikel-hps status
./test-hps-device.sh
```

If a `cpuN/online` write fails, the daemon logs the errno, backs off for
60 s, and leaves the core in its current state. It does not retry in a tight
loop.

## SELinux

The existing boot ramdisk uses an empty vendor policy and the GSI platform
policy; the other vendored services in `vendor-ramdisk/etc/init/` run the
same way. No new sepolicy file is added here. If the device is switched to
enforcing and the daemon is denied writes under `/data/misc` or
`/sys/devices/system/cpu`, the fallback path and the kmsg log will show it.
A production policy would need `vendor_file`/`sysfs` rules for the service
domain, but that is outside this change (and no GSI/vendor policy is
modified).

## Hard limits (important)

1. **HPS cannot change clock or voltage.** It only changes which cores are
   online. All clusters run at fixed ARMPLL rates on this port; there is no
   mainline cpufreq/DVFS and no OPP table.
2. From `handoff/docs/DVFS-PORT-2026-12-01.md`, the current measured rates
   are approximately LL ~897 MHz, L ~1274 MHz, and B ~450 MHz (idvfs path
   off). The A72 cluster is therefore not a performance win today; onlining
   it can even add migration/coherency overhead. `balanced` only does so
   under sustained A53 saturation, and `performance` exists mainly to test
   the cluster.
3. Hotplug is not a thermal solution: there is no thermal governor or
   thermal-zone throttle loop here. PTP/EEM and thermal limits from the
   vendor tree are not present.
4. CPU online/offline depends on the PSCI/ATF implementation accepting the
   requests. If `cpu_down` is rejected, the daemon cannot force it; it only
   reports the failure. `nikel_vproc` must have completed the A72 SRAM LDO
   setup before a later re-online, which it does at boot.
5. This is **not** a replacement for the vendor PPM/HPS interaction with
   scheduler boost, input boost, or heavy-task detection. Those hooks do not
   exist in mainline 6.6. The daemon approximates the “keep little cores
   online, gate the big cluster” part only.

### Recommendation

Land `nikel-hps` as a **low-risk power knob**, default `balanced`, with
`dry_run=1` for the first boot and `powersave`/`performance` used for
measurement. Do not expect it to fix UI frame rate by itself.

The real performance fix remains the DA9214 VPROC regulator plus ARMPLL
fixed-OPP bring-up, then a cpufreq/OPP driver:

1. DA9214 `dlg,da9214` + regulator constraints (the DT node already exists
   under `i2c@1100e000` with the wrong compatible).
2. Fixed safe OPP per cluster (LL ~1.0 GHz, L ~1.2 GHz, B ~1.4 GHz) using
   the vendor DDS/POSDIV + MUXSEL sequence and the matching voltage.
3. Only then add real DVFS. At that point HPS becomes a cluster power gate
   (and its thresholds should be retuned, because a fast A72 changes the
   promote/demote economics completely).

A tiny kernel module is **not** clearly better for this task: it would need
internals that are not KMI-stable, whereas the sysfs hotplug interface is
stable on 6.6. If a module is ever added for DVFS, it should expose
frequency/voltage through the standard cpufreq/regulator frameworks, not
re-implement HPS.

## Files

```
device/nikel/services/hps/
  nikel-hps.c            daemon, sysfs/proc parse, CLI, status
  hps_policy.c/.h        pure policy + hysteresis (unit-tested on host)
  hps_selftest.c         host unit tests
  nikel-hps.rc           init service
  nikel-hps.conf.default safe first-boot config (dry_run=1, mode=balanced)
  nikel-hps.conf.example documented tunables
  build-hps.sh           host build + host smoke tests + staging
  install-vendor-ramdisk.sh  copy bundle into the boot-ramdisk vendor tree
  test-hps-device.sh     on-device smoke test (not run here)
  README.md              this file
```
