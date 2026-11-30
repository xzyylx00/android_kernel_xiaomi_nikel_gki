# Vendor SELinux policy in the boot ramdisk

Android 15 loads **split** SELinux policy.  The supplied GSI contains only
the platform half:

```
/system/etc/selinux/plat_sepolicy.cil
/system/etc/selinux/mapping/202404.cil   (and older mappings)
/system/etc/selinux/plat_sepolicy_and_mapping.sha256
/system_ext/etc/selinux/system_ext_sepolicy.cil
/product/etc/selinux/product_sepolicy.cil
```

`init` requires the vendor half at `/vendor/etc/selinux/` before it can exec
`second_stage`:

```
precompiled_sepolicy
precompiled_sepolicy.plat_sepolicy_and_mapping.sha256
precompiled_sepolicy.system_ext_sepolicy_and_mapping.sha256
precompiled_sepolicy.product_sepolicy_and_mapping.sha256
plat_sepolicy_vers.txt
vendor_sepolicy.cil
plat_pub_versioned.cil
vendor_file_contexts
vendor_property_contexts
vendor_hwservice_contexts
vendor_service_contexts
vendor_seapp_contexts
vendor_keystore2_key_contexts
```

Our handset has no vendor partition, so this whole tree lives in the boot
ramdisk under `device/nikel/vendor-ramdisk/etc/selinux/` and is bind-mounted
as `/vendor` by `device/nikel/init-probe.c`.

The GSI's framework compatibility matrix marks **every** device HAL optional,
so a platform-only policy with an empty vendor policy is valid.  The vendor
CIL files are empty on purpose; `vendor_file_contexts` and the other context
files are empty too.

## Precompiled policy

`precompiled_sepolicy` is a binary policy compiled from the GSI's own
platform CIL plus the empty vendor policy.  `init` uses it directly when the
three hashes match; otherwise it falls back to compiling the split policy at
boot with `/system/bin/secilc`, which also works with these files.

Reproduce on the host (e2fsprogs/SELinux userspace 3.8.1 or newer):

```sh
# mount the GSI read-only somewhere
sudo mount -o loop,ro lineage-22.2-20250621-UNOFFICIAL-gsi_arm64_vN.img /mnt/gsi

mkdir -p /tmp/sepol && cd /tmp/sepol
sudo cp /mnt/gsi/system/etc/selinux/plat_sepolicy.cil .
sudo cp /mnt/gsi/system/etc/selinux/mapping/202404.cil .
sudo cp /mnt/gsi/system/system_ext/etc/selinux/system_ext_sepolicy.cil .
sudo cp /mnt/gsi/system/system_ext/etc/selinux/mapping/202404.cil system_ext_202404.cil
sudo cp /mnt/gsi/system/product/etc/selinux/product_sepolicy.cil .
sudo cp /mnt/gsi/system/product/etc/selinux/mapping/202404.cil product_202404.cil
sudo chown user *.cil

: > vendor_sepolicy.cil
: > plat_pub_versioned.cil

secilc plat_sepolicy.cil -m -M true -G -N -c 30 \
    202404.cil \
    system_ext_sepolicy.cil system_ext_202404.cil \
    product_sepolicy.cil product_202404.cil \
    plat_pub_versioned.cil vendor_sepolicy.cil \
    -o precompiled_sepolicy -f /dev/null
```

Then copy the result and the three GSI hash files:

```sh
cp precompiled_sepolicy \
   device/nikel/vendor-ramdisk/etc/selinux/
for f in \
  system/etc/selinux/plat_sepolicy_and_mapping.sha256 \
  system/system_ext/etc/selinux/system_ext_sepolicy_and_mapping.sha256 \
  system/product/etc/selinux/product_sepolicy_and_mapping.sha256; do
  base=$(basename "$f")
  cp "/mnt/gsi/$f" \
     "device/nikel/vendor-ramdisk/etc/selinux/precompiled_sepolicy.$base"
done
```

`plat_sepolicy_vers.txt` is `202404` (the mapping version present in the
GSI).  When the GSI is replaced, re-run the compile and refresh the three
hashes; if the hashes are stale, init falls back to the split compile, which
still succeeds with the empty vendor files.

The policy version passed to `secilc` (`-c 30`) matches the version init
passes to `/system/bin/secilc`; the 6.6 kernel accepts it.

`scripts/prepare-vendor-ramdisk.sh` automates the same compile with
`debugfs` (no sudo, no loop mount) and writes the policy plus the three GSI
hash files into `device/nikel/vendor-ramdisk/etc/selinux`.

## Boot-time flow

1. `init-probe` mounts the GSI at `/system_raw`, overlays it at
   `/system_root`, and bind-mounts `/vendor` from the ramdisk.
2. `init-probe` execs `/system/bin/init selinux_setup`.
3. `selinux_setup` loads `/vendor/etc/selinux/precompiled_sepolicy`
   (hash-checked), sets permissive from `androidboot.selinux=permissive`,
   restores the label of `/system/bin/init`, and re-execs `second_stage`.
4. `second_stage` imports `/vendor/etc/init/hw/init.mt6797.rc`, which runs
   `mount_all /fstab.mt6797` (data on p29).
