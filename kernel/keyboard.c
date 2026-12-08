#include "keyboard.h"
#include "types.h"

#define KB_BUFFER 256

static const char keymap[128] = {
    0,   27,  '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b', '\t',
    'q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n', 0,  'a', 's',
    'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'', '`', 0,   '\\', 'z', 'x', 'c', 'v',
    'b', 'n', 'm', ',', '.', '/', 0,   '*', 0,   ' ', 0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   '7', '8', '9', '-', '4', '5', '6', '+', '1',
    '2', '3', '0', '.', 0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
};

static const char shiftmap[128] = {
    0,   27,  '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b', '\t',
    'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n', 0,  'A', 'S',
    'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~', 0,   '|', 'Z', 'X', 'C', 'V',
    'B', 'N', 'M', '<', '>', '?', 0,   '*', 0,   ' ', 0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   '7', '8', '9', '-', '4', '5', '6', '+', '1',
    '2', '3', '0', '.', 0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
    0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0
};

static volatile u8 buffer[KB_BUFFER];
static volatile u32 head;
static volatile u32 tail;
static int shift_down;
static int caps_lock;
static int ctrl_down;
static int extended;

static void kb_push(u8 c) {
    u32 next = (head + 1u) % KB_BUFFER;
    if (next != tail) {
        buffer[head] = c;
        head = next;
    }
}

void keyboard_init(void) {
    head = 0;
    tail = 0;
    shift_down = 0;
    caps_lock = 0;
    ctrl_down = 0;
    extended = 0;
}

void keyboard_handler(void) {
    u8 scancode = inb(0x60);

    if (scancode == 0xE0) {
        extended = 1;
        return;
    }
    if (extended) {
        extended = 0;
        return;
    }

    if (scancode & 0x80) {
        u8 released = scancode & 0x7F;
        if (released == 0x2A || released == 0x36) {
            shift_down = 0;
        } else if (released == 0x1D) {
            ctrl_down = 0;
        }
        return;
    }

    if (scancode == 0x2A || scancode == 0x36) {
        shift_down = 1;
        return;
    }
    if (scancode == 0x3A) {
        caps_lock = !caps_lock;
        return;
    }
    if (scancode == 0x1D) {
        ctrl_down = 1;
        return;
    }
    if (scancode == 0x38) {
        return;
    }

    {
        char c = shift_down ? shiftmap[scancode] : keymap[scancode];
        if (c == 0) {
            return;
        }
        if (ctrl_down) {
            if (c >= 'a' && c <= 'z') {
                c = (char)(c - 'a' + 1);
            } else if (c >= 'A' && c <= 'Z') {
                c = (char)(c - 'A' + 1);
            }
        } else if (caps_lock && c >= 'a' && c <= 'z') {
            c = (char)(c - 'a' + 'A');
        } else if (caps_lock && c >= 'A' && c <= 'Z') {
            c = (char)(c - 'A' + 'a');
        }
        kb_push((u8)c);
    }
}

int keyboard_has_data(void) {
    return head != tail;
}

int keyboard_getchar(void) {
    u32 flags;
    int c = -1;

    flags = irq_save();
    if (head != tail) {
        c = (int)buffer[tail];
        tail = (tail + 1u) % KB_BUFFER;
    }
    irq_restore(flags);
    return c;
}
