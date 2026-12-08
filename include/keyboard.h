#ifndef MEOW_KEYBOARD_H
#define MEOW_KEYBOARD_H

#include "types.h"

void keyboard_init(void);
void keyboard_handler(void);
int keyboard_getchar(void);
int keyboard_has_data(void);

#endif
