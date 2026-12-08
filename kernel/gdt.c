#include "gdt.h"

static struct gdt_entry gdt[3];
static struct gdt_ptr gp;

static void gdt_set_gate(int index, u32 base, u32 limit, u8 access, u8 gran) {
    gdt[index].base_low = (u16)(base & 0xFFFF);
    gdt[index].base_middle = (u8)((base >> 16) & 0xFF);
    gdt[index].base_high = (u8)((base >> 24) & 0xFF);
    gdt[index].limit_low = (u16)(limit & 0xFFFF);
    gdt[index].granularity = (u8)(((limit >> 16) & 0x0F) | (gran & 0xF0));
    gdt[index].access = access;
}

void gdt_init(void) {
    gp.limit = (u16)(sizeof(gdt) - 1);
    gp.base = (u32)&gdt;

    gdt_set_gate(0, 0, 0, 0, 0);
    gdt_set_gate(1, 0, 0xFFFFFFFF, 0x9A, 0xCF); /* ring0 code */
    gdt_set_gate(2, 0, 0xFFFFFFFF, 0x92, 0xCF); /* ring0 data */

    gdt_flush(&gp);
}
