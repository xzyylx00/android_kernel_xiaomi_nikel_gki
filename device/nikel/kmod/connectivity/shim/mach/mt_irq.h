/* nikel shim: IRQ enums are only used without CONFIG_OF. */
#ifndef _NIKEL_MT_IRQ_H
#define _NIKEL_MT_IRQ_H
typedef enum { IRQ_SENS_EDGE = 0, IRQ_SENS_LVL = 1 } ENUM_IRQ_SENS_TYPE;
typedef enum { IRQ_LVL_LOW = 0, IRQ_LVL_HIGH = 1 } ENUM_IRQ_LVL;
typedef enum { IRQ_EDGE_FALL = 0, IRQ_EDGE_RAISE = 1, IRQ_EDGE_BOTH = 2 } ENUM_IRQ_EDGE;
#endif
