#ifndef MEOW_TIMER_H
#define MEOW_TIMER_H

#include "types.h"

void timer_init(void);
void timer_handler(void);
u32 timer_ticks(void);
void timer_sleep_ms(u32 ms);

#endif
