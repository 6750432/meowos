#ifndef MEOW_ATA_H
#define MEOW_ATA_H

#include "types.h"

int ata_init(void);
int ata_read_sector(u32 lba, void *buf);
int ata_write_sector(u32 lba, const void *buf);

#endif
