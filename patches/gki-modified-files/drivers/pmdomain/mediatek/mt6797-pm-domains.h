/* SPDX-License-Identifier: GPL-2.0-only */

#ifndef __SOC_MEDIATEK_MT6797_PM_DOMAINS_H
#define __SOC_MEDIATEK_MT6797_PM_DOMAINS_H

#include "mtk-pm-domains.h"
#include <dt-bindings/power/mt6797-power.h>

#define MT6797_SPM_CONN_PWR_CON		0x32c
#define MT6797_SPM_PWR_STATUS		0x180
#define MT6797_SPM_PWR_STATUS_2ND	0x184
#define MT6797_TOP_AXI_PROT_EN_CONN	(BIT(17) | BIT(18))

static const struct scpsys_domain_data scpsys_domain_data_mt6797[] = {
	[MT6797_POWER_DOMAIN_CONN] = {
		.name = "conn",
		.sta_mask = PWR_STATUS_CONN,
		.ctl_offs = MT6797_SPM_CONN_PWR_CON,
		.pwr_sta_offs = MT6797_SPM_PWR_STATUS,
		.pwr_sta2nd_offs = MT6797_SPM_PWR_STATUS_2ND,
		.bp_infracfg = {
			BUS_PROT_UPDATE_TOPAXI(MT6797_TOP_AXI_PROT_EN_CONN),
		},
		.caps = MTK_SCPD_KEEP_DEFAULT_OFF,
	},
};

static const struct scpsys_soc_data mt6797_scpsys_data = {
	.domains_data = scpsys_domain_data_mt6797,
	.num_domains = ARRAY_SIZE(scpsys_domain_data_mt6797),
};

#endif /* __SOC_MEDIATEK_MT6797_PM_DOMAINS_H */
