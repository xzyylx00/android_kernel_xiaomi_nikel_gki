#ifndef _NIKEL_SYNC_WRITE_H
#define _NIKEL_SYNC_WRITE_H
#include <linux/io.h>
#define mt_reg_sync_writeb(v, a)	writeb((v), (void __iomem *)(a))
#define mt_reg_sync_writew(v, a)	writew((v), (void __iomem *)(a))
#define mt_reg_sync_writel(v, a)	writel((v), (void __iomem *)(a))
#endif
