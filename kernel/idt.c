#include "idt.h"
#include "isr.h"
#include "kstring.h"

extern void isr0(void);
extern void isr1(void);
extern void isr2(void);
extern void isr3(void);
extern void isr4(void);
extern void isr5(void);
extern void isr6(void);
extern void isr7(void);
extern void isr8(void);
extern void isr9(void);
extern void isr10(void);
extern void isr11(void);
extern void isr12(void);
extern void isr13(void);
extern void isr14(void);
extern void isr15(void);
extern void isr16(void);
extern void isr17(void);
extern void isr18(void);
extern void isr19(void);
extern void isr20(void);
extern void isr21(void);
extern void isr22(void);
extern void isr23(void);
extern void isr24(void);
extern void isr25(void);
extern void isr26(void);
extern void isr27(void);
extern void isr28(void);
extern void isr29(void);
extern void isr30(void);
extern void isr31(void);
extern void isr32(void);
extern void isr33(void);
extern void isr34(void);
extern void isr35(void);
extern void isr36(void);
extern void isr37(void);
extern void isr38(void);
extern void isr39(void);
extern void isr40(void);
extern void isr41(void);
extern void isr42(void);
extern void isr43(void);
extern void isr44(void);
extern void isr45(void);
extern void isr46(void);
extern void isr47(void);

static struct idt_entry idt[256];
static struct idt_ptr idtp;

static void idt_flush(void) {
    __asm__ volatile("lidt (%0)" : : "r"(&idtp));
}

void idt_set_gate(u8 index, u32 base, u16 selector, u8 flags) {
    idt[index].base_low = (u16)(base & 0xFFFF);
    idt[index].base_high = (u16)((base >> 16) & 0xFFFF);
    idt[index].selector = selector;
    idt[index].always_zero = 0;
    idt[index].flags = flags;
}

void idt_init(void) {
    void (*stubs[48])(void) = {
        isr0,  isr1,  isr2,  isr3,  isr4,  isr5,  isr6,  isr7,
        isr8,  isr9,  isr10, isr11, isr12, isr13, isr14, isr15,
        isr16, isr17, isr18, isr19, isr20, isr21, isr22, isr23,
        isr24, isr25, isr26, isr27, isr28, isr29, isr30, isr31,
        isr32, isr33, isr34, isr35, isr36, isr37, isr38, isr39,
        isr40, isr41, isr42, isr43, isr44, isr45, isr46, isr47
    };
    u32 i;

    kmemset(idt, 0, sizeof(idt));
    for (i = 0; i < 48; i++) {
        idt_set_gate((u8)i, (u32)stubs[i], 0x08, 0x8E);
    }
    idtp.limit = (u16)(sizeof(idt) - 1);
    idtp.base = (u32)&idt;
    idt_flush();
}
