#ifndef MEOW_HEAP_H
#define MEOW_HEAP_H

#include "types.h"

void heap_init(void);
void *kmalloc(u32 size);
void kfree(void *ptr);
void *krealloc(void *ptr, u32 size);
u32 heap_used(void);
u32 heap_total(void);

#endif
