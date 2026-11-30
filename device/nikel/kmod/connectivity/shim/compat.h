/* nikel shim: small 3.18 -> 6.6 compatibility helpers for the vendor
 * BTIF/WMT code.  Force-included by the module build; keep it free of
 * kernel includes (it is expanded before the source's own includes). */
#ifndef _NIKEL_COMPAT_H
#define _NIKEL_COMPAT_H

struct nikel_timeval {
	long tv_sec;
	long tv_usec;
};

void nikel_gettimeofday(struct nikel_timeval *tv);

/* MTK AEE crash-log hook: not used in this bring-up */
#define aed_combo_exception(...) do { } while (0)

#ifndef DRIVER_ATTR
#define DRIVER_ATTR(_name, _mode, _show, _store)			\
	struct driver_attribute driver_attr_##_name = {			\
		.attr = { .name = #_name, .mode = (_mode) },		\
		.show = _show,						\
		.store = _store,					\
	}
#endif
#endif
