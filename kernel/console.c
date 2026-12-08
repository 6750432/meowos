#include "console.h"
#include "kstring.h"
#include "types.h"

#define VGA_WIDTH 80
#define VGA_HEIGHT 25
#define VGA_MEMORY ((volatile u16 *)0xB8000)

static u32 cursor_row;
static u32 cursor_col;
static u8 current_color = COLOR_GREEN;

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

/* ------------------------------------------------------------ VGA 喵 */

/* 二次元柔和配色：深蓝夜空、樱花粉、薄荷绿、天空蓝、薰衣草紫喵。
 * VGA DAC 是 6 位分量（0..63），不是 8 位喵。 */
static const u8 anime_palette[16][3] = {
    { 8, 10, 22},   /* 0  deep navy       */
    {27, 32, 54},   /* 1  periwinkle      */
    {32, 56, 44},   /* 2  mint            */
    {32, 54, 63},   /* 3  sky             */
    {63, 31, 42},   /* 4  sakura          */
    {50, 38, 63},   /* 5  lavender        */
    {63, 46, 31},   /* 6  peach           */
    {61, 57, 53},   /* 7  cream           */
    {27, 27, 38},   /* 8  muted purple    */
    {42, 46, 63},   /* 9  bright periwinkle */
    {42, 63, 52},   /* 10 bright mint     */
    {42, 58, 63},   /* 11 bright sky      */
    {63, 42, 50},   /* 12 bright sakura   */
    {56, 45, 63},   /* 13 bright lavender */
    {63, 58, 42},   /* 14 pastel yellow   */
    {63, 61, 63}    /* 15 near white      */
};

static void vga_set_anime_palette(void) {
    u32 i;
    (void)inb(0x3DA);
    /* QEMU/真实 VGA 的 DAC 组合在 256 项回绕时最稳，干脆填满整张表喵。 */
    for (i = 0; i < 256; i++) {
        const u8 *c = anime_palette[i & 15];
        outb(0x3C8, (u8)i);
        outb(0x3C9, c[0]);
        outb(0x3C9, c[1]);
        outb(0x3C9, c[2]);
    }
}

static void vga_move_cursor(void) {
    u16 pos = (u16)(cursor_row * VGA_WIDTH + cursor_col);
    outb(0x3D4, 0x0F);
    outb(0x3D5, (u8)(pos & 0xFF));
    outb(0x3D4, 0x0E);
    outb(0x3D5, (u8)((pos >> 8) & 0xFF));
}

static void vga_scroll(void) {
    u32 i;
    for (i = 0; i < (VGA_WIDTH * (VGA_HEIGHT - 1)); i++) {
        VGA_MEMORY[i] = VGA_MEMORY[i + VGA_WIDTH];
    }
    for (i = 0; i < VGA_WIDTH; i++) {
        VGA_MEMORY[(VGA_HEIGHT - 1) * VGA_WIDTH + i] =
            (u16)' ' | ((u16)current_color << 8);
    }
}

static void vga_putc(char c) {
    u16 attr = (u16)current_color << 8;

    if (c == '\n') {
        cursor_col = 0;
        cursor_row++;
    } else if (c == '\r') {
        cursor_col = 0;
    } else if (c == '\b') {
        if (cursor_col > 0) {
            cursor_col--;
        } else if (cursor_row > 0) {
            cursor_row--;
            cursor_col = VGA_WIDTH - 1;
        }
        VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_col] = (u16)' ' | attr;
    } else if (c == '\t') {
        u32 i;
        for (i = 0; i < 4; i++) {
            vga_putc(' ');
        }
        return;
    } else if ((u8)c >= 32 && (u8)c < 127) {
        VGA_MEMORY[cursor_row * VGA_WIDTH + cursor_col] = (u16)(u8)c | attr;
        cursor_col++;
        if (cursor_col >= VGA_WIDTH) {
            cursor_col = 0;
            cursor_row++;
        }
    } else {
        /* 中文等 UTF-8 字节在 VGA 字体里没有，安静地只走串口喵。 */
        return;
    }

    if (cursor_row >= VGA_HEIGHT) {
        vga_scroll();
        cursor_row = VGA_HEIGHT - 1;
    }
    vga_move_cursor();
}

void console_init(void) {
    serial_init();
    vga_set_anime_palette();
    serial_length = 0;
    cursor_row = 0;
    cursor_col = 0;
    current_color = COLOR_GREEN;
    console_clear();
}

void console_clear(void) {
    u32 i;
    for (i = 0; i < VGA_WIDTH * VGA_HEIGHT; i++) {
        VGA_MEMORY[i] = (u16)' ' | ((u16)current_color << 8);
    }
    cursor_row = 0;
    cursor_col = 0;
    vga_move_cursor();
}

void console_set_color(u8 color) {
    current_color = color;
}

void console_putc(char c) {
    serial_queue(c);
    vga_putc(c);
}

void console_flush(void) {
    serial_drain();
}

void console_write(const char *s) {
    while (s != NULL && *s != '\0') {
        console_putc(*s++);
    }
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
