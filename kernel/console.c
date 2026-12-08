#include "console.h"
#include "kstring.h"
#include "types.h"
#include "video.h"

/* ------------------------------------------------------------ 串口喵 */

#define COM1 0x3F8
#define SERIAL_BUFFER 4096

static char serial_buffer[SERIAL_BUFFER];
static u32 serial_length;

static void serial_drain(void) {
    u32 i;
    for (i = 0; i < serial_length; i++) {
        serial_putc(serial_buffer[i]);
    }
    serial_length = 0;
}

static void serial_queue(char c) {
    if (serial_length >= SERIAL_BUFFER) {
        serial_drain();
    }
    serial_buffer[serial_length++] = c;
    if (c == '\n' || c == '\r' || c == '\b') {
        serial_drain();
    }
}

void serial_init(void) {
    outb(COM1 + 1, 0x00); /* 关串口中断 */
    outb(COM1 + 3, 0x80); /* 打开 DLAB */
    outb(COM1 + 0, 0x01); /* 115200 baud */
    outb(COM1 + 1, 0x00);
    outb(COM1 + 3, 0x03); /* 8N1 */
    outb(COM1 + 2, 0x01); /* FIFO 打开但不清空，免得吃掉启动前输入喵 */
    outb(COM1 + 4, 0x0B); /* IRQ 关闭，轮询 */
}

void serial_putc(char c) {
    u32 guard = 0;
    while ((inb(COM1 + 5) & 0x20) == 0) {
        guard++;
        if (guard > 100000u) {
            return;
        }
    }
    outb(COM1, (u8)c);
}

int serial_read(void) {
    if (inb(COM1 + 5) & 0x01) {
        return (int)inb(COM1);
    }
    return -1;
}

/* ------------------------------------------------------------ 帧缓冲控制台喵 */

#define FONT_ADDR ((const u8 *)0x4000)

static u32 *fb;
static u32 fb_width;
static u32 fb_height;
static u32 fb_pitch;
static u32 cursor_row;
static u32 cursor_col;
static u32 current_color = COLOR_GREEN;

static void fb_clear_cell(u32 row, u32 col) {
    u32 x, y;
    u32 *p;
    if (fb == NULL) return;
    p = fb + row * 16 * (fb_pitch / 4) + col * 8;
    for (y = 0; y < 16; y++) {
        for (x = 0; x < 8; x++) p[x] = COLOR_BLACK;
        p += fb_pitch / 4;
    }
}

static void fb_draw_char(u32 row, u32 col, u8 ch) {
    const u8 *glyph;
    u32 x, y;
    u32 *p;
    if (fb == NULL) return;
    glyph = FONT_ADDR + (u32)ch * 16;
    p = fb + row * 16 * (fb_pitch / 4) + col * 8;
    for (y = 0; y < 16; y++) {
        u8 bits = glyph[y];
        for (x = 0; x < 8; x++) {
            p[x] = (bits & (0x80u >> x)) ? current_color : COLOR_BLACK;
        }
        p += fb_pitch / 4;
    }
}

static void fb_scroll(void) {
    u8 *base;
    u32 y;
    if (fb == NULL) return;
    base = (u8 *)fb;
    kmemmove(base, base + 16 * fb_pitch, (fb_height - 16) * fb_pitch);
    for (y = fb_height - 16; y < fb_height; y++) {
        u32 *row = (u32 *)(base + y * fb_pitch);
        u32 x;
        for (x = 0; x < fb_width; x++) row[x] = COLOR_BLACK;
    }
    cursor_row = (fb_height / 16) - 1;
}

void console_init(void) {
    serial_init();
    serial_length = 0;
    if (!video_init()) {
        fb = NULL;
        return;
    }
    fb = (u32 *)video_framebuffer();
    fb_width = video_width();
    fb_height = video_height();
    fb_pitch = video_pitch();
    cursor_row = 0;
    cursor_col = 0;
    current_color = COLOR_GREEN;
    console_clear();
}

void console_clear(void) {
    u32 y, x;
    if (fb == NULL) return;
    for (y = 0; y < fb_height; y++) {
        u32 *row = (u32 *)((u8 *)fb + y * fb_pitch);
        for (x = 0; x < fb_width; x++) row[x] = COLOR_BLACK;
    }
    cursor_row = 0;
    cursor_col = 0;
}

void console_set_color(u32 color) {
    current_color = color;
}

void console_putc(char c) {
    serial_queue(c);
    if (fb == NULL) return;

    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
    } else if (c == '\r') {
        cursor_col = 0;
    } else if (c == '\b') {
        if (cursor_col > 0) cursor_col--;
        else if (cursor_row > 0) {
            cursor_row--;
            cursor_col = 80 - 1;
        }
        fb_clear_cell(cursor_row, cursor_col);
    } else if (c == '\t') {
        u32 i;
        for (i = 0; i < 4; i++) console_putc(' ');
        return;
    } else if ((u8)c >= 32 && (u8)c < 127) {
        fb_clear_cell(cursor_row, cursor_col);
        fb_draw_char(cursor_row, cursor_col, (u8)c);
        cursor_col++;
        if (cursor_col >= 80) {
            cursor_col = 0;
            cursor_row++;
        }
    } else {
        return;
    }

    if (cursor_row >= fb_height / 16) fb_scroll();
}

void console_flush(void) {
    serial_drain();
}

void console_write(const char *s) {
    while (s != NULL && *s != '\0') console_putc(*s++);
    console_flush();
}

/* ------------------------------------------------------------ printf 喵 */

typedef __builtin_va_list va_list;
#define va_start(ap, last) __builtin_va_start(ap, last)
#define va_end(ap) __builtin_va_end(ap)
#define va_arg(ap, type) __builtin_va_arg(ap, type)
#define vformat vformat_impl

typedef struct {
    char *out;
    u32 size;
    u32 pos;
} OutBuf;

static void out_char(OutBuf *b, char c) {
    if (b->pos + 1 < b->size) {
        b->out[b->pos] = c;
    }
    b->pos++;
}

static void out_str(OutBuf *b, const char *s) {
    while (s != NULL && *s != '\0') {
        out_char(b, *s++);
    }
}

static void out_uint(OutBuf *b, u32 value, u32 base, int uppercase,
                     int width, char pad) {
    char tmp[32];
    const char *digits = uppercase ? "0123456789ABCDEF" : "0123456789abcdef";
    int n = 0;
    int i;

    if (value == 0) {
        tmp[n++] = '0';
    } else {
        while (value > 0) {
            tmp[n++] = digits[value % base];
            value /= base;
        }
    }
    while (n < width) {
        tmp[n++] = pad;
    }
    for (i = n - 1; i >= 0; i--) {
        out_char(b, tmp[i]);
    }
}

static int vformat(OutBuf *b, const char *fmt, va_list ap) {
    while (*fmt != '\0') {
        if (*fmt != '%') {
            out_char(b, *fmt++);
            continue;
        }
        fmt++;
        if (*fmt == '\0') {
            break;
        }

        int width = 0;
        char pad = ' ';
        if (*fmt == '0') {
            pad = '0';
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }

        if (*fmt == 'd' || *fmt == 'i') {
            int value = va_arg(ap, int);
            if (value < 0) {
                out_char(b, '-');
                out_uint(b, (u32)(-value), 10, 0, width > 0 ? width - 1 : 0, pad);
            } else {
                out_uint(b, (u32)value, 10, 0, width, pad);
            }
        } else if (*fmt == 'u') {
            out_uint(b, va_arg(ap, u32), 10, 0, width, pad);
        } else if (*fmt == 'x') {
            out_uint(b, va_arg(ap, u32), 16, 0, width, pad);
        } else if (*fmt == 'X') {
            out_uint(b, va_arg(ap, u32), 16, 1, width, pad);
        } else if (*fmt == 'c') {
            out_char(b, (char)va_arg(ap, int));
        } else if (*fmt == 's') {
            out_str(b, va_arg(ap, const char *));
        } else if (*fmt == '%') {
            out_char(b, '%');
        } else {
            out_char(b, '%');
            out_char(b, *fmt);
        }
        fmt++;
    }
    if (b->size > 0) {
        u32 end = b->pos < b->size ? b->pos : b->size - 1;
        b->out[end] = '\0';
    }
    return (int)b->pos;
}

int kvsnprintf(char *out, u32 size, const char *fmt, meow_va_list ap) {
    OutBuf b;
    b.out = out;
    b.size = size;
    b.pos = 0;
    return vformat_impl(&b, fmt, ap);
}

int ksnprintf(char *out, u32 size, const char *fmt, ...) {
    OutBuf b;
    va_list ap;
    int written;

    b.out = out;
    b.size = size;
    b.pos = 0;
    va_start(ap, fmt);
    written = vformat_impl(&b, fmt, ap);
    va_end(ap);
    return written;
}

void console_printf(const char *fmt, ...) {
    char buffer[512];
    OutBuf b;
    va_list ap;
    b.out = buffer;
    b.size = sizeof(buffer);
    b.pos = 0;
    va_start(ap, fmt);
    vformat_impl(&b, fmt, ap);
    va_end(ap);
    console_write(buffer);
}
