#include "timer.h"
#include "types.h"

#define PIT_FREQUENCY 1193182u
#define TICK_HZ 100u

static volatile u32 ticks;

void timer_init(void) {
    u32 divisor = PIT_FREQUENCY / TICK_HZ;
    ticks = 0;

    outb(0x43, 0x36);
    outb(0x40, (u8)(divisor & 0xFF));
    outb(0x40, (u8)((divisor >> 8) & 0xFF));
}

void timer_handler(void) {
    ticks++;
}

u32 timer_ticks(void) {
    return ticks;
}

void timer_sleep_ms(u32 ms) {
    u32 target = ticks + (ms / 10u) + 1u;
    while (ticks < target) {
        hlt();
    }
}
