/* nikel shim: PMIC hooks used by the vendor WMT code.  The CONNSYS rails
 * are managed by nikel_consys.ko, so these are no-ops. */
#ifndef _NIKEL_UPmu_COMMON_H
#define _NIKEL_UPmu_COMMON_H
#include <linux/types.h>
enum {
	PMIC_RG_VCN18_ON_CTRL = 0,
	PMIC_RG_VCN28_ON_CTRL,
	PMIC_RG_VCN33_ON_CTRL_BT,
	PMIC_RG_VCN33_ON_CTRL_WIFI,
	PMIC_TYPE_MAX,
};
static inline unsigned int pmic_set_register_value(unsigned int id, unsigned int val)
{
	return 0;
}
static inline unsigned int pmic_get_register_value(unsigned int id)
{
	return 0;
}
#endif
