#ifndef MEOW_DISKFS_H
#define MEOW_DISKFS_H

#include "types.h"

int diskfs_init(void);
int diskfs_ready(void);
int diskfs_sync_file(const char *name, const char *data, u32 len);
int diskfs_delete_file(const char *name);

#endif
