#include "input.h"
#include "console.h"
#include "keyboard.h"
#include "types.h"

static int swallow_lf;

void input_init(void) {
    swallow_lf = 0;
}

int input_getchar(void) {
    int c = serial_read();
    if (c >= 0) {
        return c;
    }
    return keyboard_getchar();
}

int input_readline(char *buffer, u32 size, const char *prompt) {
    u32 length = 0;

    console_set_color(COLOR_PINK);
    console_write(prompt);
    console_set_color(COLOR_GREEN);

    for (;;) {
        int c = input_getchar();
        if (c < 0) {
            hlt();
            continue;
        }

        if (c == '\r') {
            swallow_lf = 1;
            c = '\n';
        } else if (c == '\n' && swallow_lf) {
            swallow_lf = 0;
            continue;
        } else {
            swallow_lf = 0;
        }

        if (c == '\n') {
            console_putc('\n');
            buffer[length] = '\0';
            return (int)length;
        }

        if (c == '\b' || c == 127) {
            if (length > 0) {
                length--;
                console_write("\b \b");
            }
            continue;
        }

        if (c == 3) { /* Ctrl-C */
            console_write("^C\n");
            buffer[0] = '\0';
            return 0;
        }

        if (c == 12) { /* Ctrl-L */
            console_clear();
            console_set_color(COLOR_PINK);
            console_write(prompt);
            console_set_color(COLOR_GREEN);
            {
                u32 i;
                for (i = 0; i < length; i++) {
                    console_putc(buffer[i]);
                }
            }
            continue;
        }

        if (c == '\t') {
            c = ' ';
        }

        if (c >= 32 && length + 1 < size) {
            buffer[length++] = (char)c;
            console_putc((char)c);
            console_flush();
        }
    }
}
