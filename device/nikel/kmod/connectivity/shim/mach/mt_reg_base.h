/* nikel shim: register bases used only on the non-DT path. */
#ifndef _NIKEL_MT_REG_BASE_H
#define _NIKEL_MT_REG_BASE_H
#define BTIF_BASE		0x1100c000
#define AP_DMA_BASE		0x11000000
#define BTIF_TX_DMA_OFFSET	0x880
#define BTIF_RX_DMA_OFFSET	0x900
#define TOPCKGEN_BASE		0x10000000
#define INFRACFG_AO_BASE	0x10001000
#define PERICFG_BASE		0x10003000
#define SPM_BASE		0x10006000
#define RGU_BASE		0x10007000
#endif
