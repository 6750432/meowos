#include "console.h"
#include "fs.h"
#include "diskfs.h"
#include "gdt.h"
#include "heap.h"
#include "idt.h"
#include "input.h"
#include "keyboard.h"
#include "lang.h"
#include "pic.h"
#include "shell.h"
#include "timer.h"
#include "types.h"

static const char *BOOT_BANNER =
    "\n"
    "  /\\_/\\   MeowOS 0.8\n"
    " ( o.o )  a tiny pure-C operating system\n"
    "  > ^ <   with a MeowLang shell\n"
    "\n";

void kernel_main(u32 magic, void *mbi) {
    (void)mbi;

    console_init();
    console_set_color(COLOR_PINK);
    console_write(BOOT_BANNER);
    console_set_color(COLOR_GREEN);
    console_write("喵OS：一台会喵的电脑喵。\n");

    if (magic != 0x2BADB002) {
        console_set_color(COLOR_RED);
        console_printf("喵！引导 magic 不对（%x），MeowBoot/Multiboot 都没接上喵。\n", magic);
        console_set_color(COLOR_GREEN);
        for (;;) {
            cli();
            hlt();
        }
    }

    heap_init();
    gdt_init();
    idt_init();
    pic_remap();
    keyboard_init();
    timer_init();
    input_init();
    fs_init();
    diskfs_init();
    lang_init();

    console_write("[ok] GDT / IDT / PIC\n");
    console_write("[ok] PIT 100 Hz / PS2 keyboard\n");
    console_printf("[ok] heap: %u KiB\n", heap_total() / 1024u);
    console_printf("[ok] ramfs: %d files\n", fs_count());
    console_write("[ok] MeowLang engine loaded\n");
    console_write("Type 'help' or '帮助' and end lines with 'meow' or '喵'.\n\n");

    sti();
    shell_run();
}
