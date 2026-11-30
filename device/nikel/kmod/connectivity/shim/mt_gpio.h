/* nikel shim: GPIO calls in the WMT platform debug paths are no-ops. */
#ifndef _NIKEL_MT_GPIO_H
#define _NIKEL_MT_GPIO_H
#include <linux/types.h>
static inline int mt_set_gpio_dir(unsigned int pin, unsigned int dir) { return 0; }
static inline int mt_set_gpio_mode(unsigned int pin, unsigned int mode) { return 0; }
static inline int mt_set_gpio_out(unsigned int pin, unsigned int out) { return 0; }
static inline int mt_set_gpio_pull_enable(unsigned int pin, unsigned int en) { return 0; }
static inline int mt_set_gpio_pull_select(unsigned int pin, unsigned int sel) { return 0; }
#endif
