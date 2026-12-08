#ifndef MEOW_FS_H
#define MEOW_FS_H

#include "types.h"

#define FS_MAX_FILES 16
#define FS_NAME_MAX 32
#define FS_DATA_MAX 4096

void fs_init(void);
int fs_write(const char *name, const char *data, u32 length);
int fs_exists(const char *name);
const char *fs_read(const char *name);
u32 fs_size(const char *name);
int fs_delete(const char *name);
void fs_list(void);
int fs_count(void);
const char *fs_name_at(int index);
u32 fs_size_at(int index);

#endif
