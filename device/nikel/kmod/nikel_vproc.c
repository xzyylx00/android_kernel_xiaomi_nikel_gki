// SPDX-License-Identifier: GPL-2.0
/*
 * nikel_vproc - MT6797 big-cluster (A72) power helper.
 *
 * The A72 cluster's SRAM LDO is only reachable through MediaTek ATF SMCs.
 * Keep that in a loadable module stored in the ramdisk (this device has no
 * vendor partition), so the GKI core image stays untouched.
 *
 * Interface (/sys/kernel/nikel-vproc/):
 *   sram_ldo      write mV*100            -> SMC 0xC20003BF
 *   idvfs_enable  write "ctrl vproc vsram"-> SMC 0xC20003B0
 *   smc           write "id a0 a1 a2"     -> generic SMC (diagnostics)
 *   status        read last SMC return
 */

#include <linux/module.h>
#include <linux/kobject.h>
#include <linux/sysfs.h>
#include <linux/string.h>
#include <linux/slab.h>
#include <linux/arm-smccc.h>

#define MTK_SIP_IDVFS_BIGIDVFSENABLE	0xC20003B0ULL
#define MTK_SIP_IDVFS_BIGIDVFSSRAMLDOSET	0xC20003BFULL

static struct kobject *nikel_kobj;
static int last_rc = -1;

static int nikel_smc(u64 id, u64 a0, u64 a1, u64 a2)
{
	struct arm_smccc_res res;

	arm_smccc_smc(id, a0, a1, a2, 0, 0, 0, 0, &res);
	return (int)res.a0;
}

static ssize_t sram_ldo_store(struct kobject *k, struct kobj_attribute *a,
			      const char *buf, size_t count)
{
	unsigned int mv;

	if (kstrtouint(buf, 0, &mv))
		return -EINVAL;
	last_rc = nikel_smc(MTK_SIP_IDVFS_BIGIDVFSSRAMLDOSET, mv, 0, 0);
	pr_info("nikel-vproc: SRAM LDO %u (x100mV) -> %d\n", mv, last_rc);
	return count;
}

static ssize_t idvfs_enable_store(struct kobject *k, struct kobj_attribute *a,
				  const char *buf, size_t count)
{
	unsigned int ctrl, vproc, vsram;
	int n;

	n = sscanf(buf, "%x %u %u", &ctrl, &vproc, &vsram);
	if (n != 3)
		return -EINVAL;
	last_rc = nikel_smc(MTK_SIP_IDVFS_BIGIDVFSENABLE, ctrl, vproc, vsram);
	pr_info("nikel-vproc: idvfs ctrl=%#x vproc=%u vsram=%u -> %d\n",
		ctrl, vproc, vsram, last_rc);
	return count;
}

static ssize_t smc_store(struct kobject *k, struct kobj_attribute *a,
			 const char *buf, size_t count)
{
	unsigned long long id;
	unsigned int a0, a1, a2;
	int n;

	n = sscanf(buf, "%lli %i %i %i", &id, &a0, &a1, &a2);
	if (n < 1)
		return -EINVAL;
	last_rc = nikel_smc(id, a0, a1, a2);
	pr_info("nikel-vproc: smc %#llx(%#x,%#x,%#x) -> %d\n",
		id, a0, a1, a2, last_rc);
	return count;
}

static ssize_t status_show(struct kobject *k, struct kobj_attribute *a,
			   char *buf)
{
	return scnprintf(buf, PAGE_SIZE, "%d\n", last_rc);
}

static struct kobj_attribute sram_ldo_attr = __ATTR_WO(sram_ldo);
static struct kobj_attribute idvfs_enable_attr = __ATTR_WO(idvfs_enable);
static struct kobj_attribute smc_attr = __ATTR_WO(smc);
static struct kobj_attribute status_attr = __ATTR_RO(status);

static struct attribute *nikel_attrs[] = {
	&sram_ldo_attr.attr,
	&idvfs_enable_attr.attr,
	&smc_attr.attr,
	&status_attr.attr,
	NULL,
};

static const struct attribute_group nikel_group = {
	.attrs = nikel_attrs,
};

static int __init nikel_vproc_init(void)
{
	int ret;

	nikel_kobj = kobject_create_and_add("nikel-vproc", kernel_kobj);
	if (!nikel_kobj)
		return -ENOMEM;

	ret = sysfs_create_group(nikel_kobj, &nikel_group);
	if (ret) {
		kobject_put(nikel_kobj);
		return ret;
	}
	pr_info("nikel-vproc: loaded\n");
	return 0;
}

static void __exit nikel_vproc_exit(void)
{
	sysfs_remove_group(nikel_kobj, &nikel_group);
	kobject_put(nikel_kobj);
}

module_init(nikel_vproc_init);
module_exit(nikel_vproc_exit);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("MT6797 nikel A72 VPROC/SRAM LDO helper");
