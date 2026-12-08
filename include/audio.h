#ifndef MEOW_AUDIO_H
#define MEOW_AUDIO_H

#include "types.h"

int audio_play(const u8 *data, u32 len, u32 rate);
void audio_stop(void);
void audio_irq_handler(void);

#endif
