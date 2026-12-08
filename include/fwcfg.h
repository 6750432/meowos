#ifndef MEOW_FWCFG_H
#define MEOW_FWCFG_H

#include "types.h"

int fw_cfg_find(const char *name, u16 *key, u32 *size);
void fw_cfg_select(u16 key);
u8 fw_cfg_read8(void);
void fw_cfg_read_block(void *buf, u32 len);

#endif
