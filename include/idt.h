#ifndef MEOW_IDT_H
#define MEOW_IDT_H

#include "types.h"

struct idt_entry {
    u16 base_low;
    u16 selector;
    u8 always_zero;
    u8 flags;
    u16 base_high;
} __attribute__((packed));

struct idt_ptr {
    u16 limit;
    u32 base;
} __attribute__((packed));

void idt_init(void);
void idt_set_gate(u8 index, u32 base, u16 selector, u8 flags);

#endif
