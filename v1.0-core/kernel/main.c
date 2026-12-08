#include "types.h"

#define COM1 0x3F8

static void serial_init(void) {
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x80);
    outb(COM1 + 0, 0x01);
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03);
    outb(COM1 + 2, 0x01);
    outb(COM1 + 4, 0x0B);
}

static void serial_putc(char c) {
    while ((inb(COM1 + 5) & 0x20) == 0) {}
    outb(COM1, (u8)c);
}

static void serial_puts(const char *s) {
    while (*s) serial_putc(*s++);
}

void kmain64(void) {
    serial_init();
    serial_puts("MeowOS v1.0 x86_64 long mode\n");
    serial_puts("M0: trampoline + 4-level paging + 64-bit C\n");
    for (;;) {
        __asm__ volatile("hlt");
    }
}
