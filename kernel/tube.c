#include "tube.h"
#include "console.h"
#include "fs.h"
#include "keyboard.h"
#include "types.h"
#include "video.h"

static void tube_menu(void) {
    console_clear();
    console_set_color(COLOR_PINK);
    console_write("MeowTube 0.9 / 喵管\n\n");
    console_set_color(COLOR_CYAN);
    console_write("  [1] play fw_cfg clip / 本地片段\n");
    console_write("  [2] BiliBridge netplay / 联网看\n");
    console_write("  [3] list persistent files / 文件\n");
    console_set_color(COLOR_GREEN);
    console_write("\n  Esc / q: back to shell\n\n");
    console_write("  local:  make run-video VIDEO=...\n");
    console_write("  net:    tools/netbridge.py --loop ...\n");
}

void tube_run(void) {
    for (;;) {
        int c;
        tube_menu();
        do { c = keyboard_getchar(); if (c < 0) hlt(); } while (c < 0);
        if (c == 27 || c == 'q') return;
        if (c == '1') { video_play_fw_cfg(); }
        else if (c == '2') { video_netplay(); }
        else if (c == '3') {
            console_clear();
            console_set_color(COLOR_CYAN);
            console_write("Persistent files / 文件:\n");
            console_set_color(COLOR_GREEN);
            fs_list();
            console_write("\nPress any key...\n");
            while (keyboard_getchar() < 0) hlt();
        }
    }
}
