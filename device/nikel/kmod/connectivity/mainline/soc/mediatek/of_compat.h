/* SPDX-License-Identifier: GPL-2.0-only */
/* nikel: 6.6 compatibility for the two reserved-memory helpers added later. */
#ifndef NIKEL_OF_COMPAT_H
#define NIKEL_OF_COMPAT_H
#include <linux/of.h>
#include <linux/of_reserved_mem.h>
#include <linux/ioport.h>

static inline int of_reserved_mem_region_count(struct device_node *np)
{
	return of_count_phandle_with_args(np, "memory-region", NULL);
}

static inline int of_reserved_mem_region_to_resource(struct device_node *np,
						     int idx,
						     struct resource *res)
{
	struct device_node *target;
	struct reserved_mem *rmem;

	target = of_parse_phandle(np, "memory-region", idx);
	if (!target)
		return -ENODEV;
	rmem = of_reserved_mem_lookup(target);
	of_node_put(target);
	if (!rmem)
		return -ENODEV;
	res->name = "reserved";
	res->start = rmem->base;
	res->end = rmem->base + rmem->size - 1;
	res->flags = IORESOURCE_MEM;
	return 0;
}
#endif
