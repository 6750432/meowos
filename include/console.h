#ifndef MEOW_CONSOLE_H
#define MEOW_CONSOLE_H

#include "types.h"

#define COLOR_BLACK 0x00
#define COLOR_GREEN 0x0A
#define COLOR_CYAN 0x0B
#define COLOR_RED 0x0C
#define COLOR_PINK 0x0D
#define COLOR_YELLOW 0x0E
#define COLOR_WHITE 0x0F

void serial_init(void);
void serial_putc(char c);
int serial_read(void);

void console_init(void);
void console_clear(void);
void console_putc(char c);
void console_write(const char *s);
void console_flush(void);
void console_set_color(u8 color);
void console_printf(const char *fmt, ...);

typedef __builtin_va_list meow_va_list;
int kvsnprintf(char *out, u32 size, const char *fmt, meow_va_list ap);
int ksnprintf(char *out, u32 size, const char *fmt, ...);

#endif
