#ifndef MEOW_INPUT_H
#define MEOW_INPUT_H

#include "types.h"

void input_init(void);
int input_getchar(void);
int input_readline(char *buffer, u32 size, const char *prompt);

#endif
