#ifndef MEOW_CONSOLE_H
#define MEOW_CONSOLE_H

#include "types.h"

#define COLOR_BLACK  0x0B0F1A
#define COLOR_GREEN  0xA8FFD0
#define COLOR_CYAN   0xA8E8FF
#define COLOR_RED    0xFFA8C8
#define COLOR_PINK   0xE0B7FF
#define COLOR_YELLOW 0xFFE6A8
#define COLOR_WHITE  0xFFF5FF

void serial_init(void);
void serial_putc(char c);
int serial_read(void);

void console_init(void);
void console_clear(void);
void console_putc(char c);
void console_write(const char *s);
void console_flush(void);
void console_set_color(u32 color);
void console_printf(const char *fmt, ...);

typedef __builtin_va_list meow_va_list;
int kvsnprintf(char *out, u32 size, const char *fmt, meow_va_list ap);
int ksnprintf(char *out, u32 size, const char *fmt, ...);

#endif
