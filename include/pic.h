#ifndef MEOW_PIC_H
#define MEOW_PIC_H

#include "types.h"

void pic_remap(void);
void pic_send_eoi(u8 irq);

#endif
