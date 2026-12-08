#ifndef MEOW_ISR_H
#define MEOW_ISR_H

#include "types.h"

typedef struct {
    u32 gs;
    u32 fs;
    u32 es;
    u32 ds;
    u32 edi;
    u32 esi;
    u32 ebp;
    u32 esp;
    u32 ebx;
    u32 edx;
    u32 ecx;
    u32 eax;
    u32 int_no;
    u32 err_code;
    u32 eip;
    u32 cs;
    u32 eflags;
} registers_t;

void isr_handler(registers_t *regs);

#endif
