#include "audio.h"
#include "types.h"

#define SB_BASE 0x220
#define SB_RESET (SB_BASE + 0x6)
#define SB_READ  (SB_BASE + 0xA)
#define SB_WRITE (SB_BASE + 0xC)
#define SB_STATUS (SB_BASE + 0xE)

static volatile int audio_done;

static int dsp_write(u8 value) {
    u32 i;
    for (i = 0; i < 100000; i++) {
        if ((inb(SB_STATUS) & 0x80) == 0) {
            outb(SB_WRITE, value);
            return 1;
        }
    }
    return 0;
}

static int dsp_reset(void) {
    int i, v;
    outb(SB_RESET, 1);
    for (i = 0; i < 10000; i++) inb(0x80);
    outb(SB_RESET, 0);
    for (i = 0; i < 100000; i++) {
        if (inb(SB_STATUS) & 0x80) {
            v = inb(SB_READ);
            if (v == 0xAA) return 1;
        }
    }
    return 0;
}

void audio_irq_handler(void) {
    (void)inb(SB_STATUS);
    (void)inb(SB_READ);
    audio_done = 1;
}

int audio_play(const u8 *data, u32 len, u32 rate) {
    u32 addr = (u32)data;
    u32 count = len - 1;
    if (len == 0 || len > 65535 || !dsp_reset()) return 0;
    audio_done = 0;

    outb(0x0A, 0x05);           /* mask DMA1 */
    outb(0x0C, 0x00);           /* clear flip-flop */
    outb(0x0B, 0x49);           /* single, increment, memory->device */
    outb(0x02, (u8)(addr & 0xFF));
    outb(0x02, (u8)((addr >> 8) & 0xFF));
    outb(0x83, (u8)((addr >> 16) & 0xFF));
    outb(0x03, (u8)(count & 0xFF));
    outb(0x03, (u8)((count >> 8) & 0xFF));
    outb(0x0A, 0x01);           /* unmask DMA1 */

    dsp_write(0xD1);            /* speaker on */
    dsp_write(0x41);            /* output sample rate */
    dsp_write((u8)(rate >> 8));
    dsp_write((u8)(rate & 0xFF));
    dsp_write(0x14);            /* 8-bit single-cycle DMA */
    dsp_write((u8)(count & 0xFF));
    dsp_write((u8)((count >> 8) & 0xFF));
    return 1;
}

void audio_stop(void) {
    dsp_write(0xD3);
    outb(0x0A, 0x05);
}
