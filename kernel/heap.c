#include "heap.h"

/* 一块 8 MiB 的静态猫砂盆，简单 first-fit + 合并空闲块喵。 */

#define HEAP_SIZE (8u * 1024u * 1024u)
#define ALIGN8(x) (((x) + 7u) & ~7u)

typedef struct Block {
    u32 size;
    u32 free;
    struct Block *next;
} Block;

static u8 heap_area[HEAP_SIZE] __attribute__((aligned(16)));
static Block *head;
static u32 used_bytes;

void heap_init(void) {
    head = (Block *)heap_area;
    head->size = HEAP_SIZE - (u32)sizeof(Block);
    head->free = 1;
    head->next = NULL;
    used_bytes = 0;
}

void *kmalloc(u32 size) {
    Block *block;
    u32 need;

    if (size == 0) {
        return NULL;
    }
    need = ALIGN8(size);

    for (block = head; block != NULL; block = block->next) {
        if (!block->free || block->size < need) {
            continue;
        }
        if (block->size >= need + (u32)sizeof(Block) + 16u) {
            Block *rest = (Block *)((u8 *)block + sizeof(Block) + need);
            rest->size = block->size - need - (u32)sizeof(Block);
            rest->free = 1;
            rest->next = block->next;
            block->next = rest;
            block->size = need;
        }
        block->free = 0;
        used_bytes += block->size;
        return (void *)((u8 *)block + sizeof(Block));
    }
    return NULL;
}

void kfree(void *ptr) {
    Block *block;

    if (ptr == NULL) {
        return;
    }
    block = (Block *)((u8 *)ptr - sizeof(Block));
    if (block->free) {
        return;
    }
    block->free = 1;
    used_bytes -= block->size;

    while (block->next != NULL && block->next->free) {
        Block *next = block->next;
        block->size += (u32)sizeof(Block) + next->size;
        block->next = next->next;
    }

    /* 如果前一个块也空闲，合并进去喵。堆不大，线性找一下就好。 */
    if (block != head) {
        Block *prev = head;
        while (prev->next != NULL && prev->next != block) {
            prev = prev->next;
        }
        if (prev->next == block && prev->free) {
            prev->size += (u32)sizeof(Block) + block->size;
            prev->next = block->next;
        }
    }
}

void *krealloc(void *ptr, u32 size) {
    Block *block;
    void *fresh;
    u32 old_size;
    u32 copy;

    if (ptr == NULL) {
        return kmalloc(size);
    }
    if (size == 0) {
        kfree(ptr);
        return NULL;
    }

    block = (Block *)((u8 *)ptr - sizeof(Block));
    old_size = block->size;
    if (old_size >= size) {
        return ptr;
    }

    fresh = kmalloc(size);
    if (fresh == NULL) {
        return NULL;
    }
    copy = old_size < size ? old_size : size;
    {
        u8 *dst = (u8 *)fresh;
        u8 *src = (u8 *)ptr;
        u32 i;
        for (i = 0; i < copy; i++) {
            dst[i] = src[i];
        }
    }
    kfree(ptr);
    return fresh;
}

u32 heap_used(void) {
    return used_bytes;
}

u32 heap_total(void) {
    return HEAP_SIZE;
}
