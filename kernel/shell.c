#include "shell.h"
#include "console.h"
#include "fs.h"
#include "heap.h"
#include "input.h"
#include "kstring.h"
#include "lang.h"
#include "timer.h"
#include "types.h"

#define LINE_MAX 512
#define EDIT_MAX 3900

static void strip_terminator(char *line) {
    u32 len;
    ktrim(line);
    len = kstrlen(line);

    if (len >= 4 && kstrcmp(line + len - 4, "meow") == 0 &&
        (len == 4 || line[len - 5] == ' ' || line[len - 5] == '\t')) {
        line[len - 4] = '\0';
    } else if (len >= 3 && kstrncmp(line + len - 3, "喵", 3) == 0) {
        line[len - 3] = '\0';
    } else if (len >= 1 && line[len - 1] == ';') {
        line[len - 1] = '\0';
    }
    ktrim(line);
}

static int parse_command(char *line, char **args) {
    char *p = line;
    while (*p != '\0' && *p != ' ' && *p != '\t') {
        p++;
    }
    if (*p != '\0') {
        *p = '\0';
        p++;
        while (*p == ' ' || *p == '\t') {
            p++;
        }
    }
    *args = p;
    ktrim(*args);
    return 0;
}

static void cmd_help(void) {
    console_set_color(COLOR_CYAN);
    console_write("MeowOS commands / 喵命令:\n");
    console_set_color(COLOR_GREEN);
    console_write("  help, 帮助             this help\n");
    console_write("  ls, 列                 list files\n");
    console_write("  cat FILE, 看 FILE      show a file\n");
    console_write("  run FILE, 跑 FILE      run a MeowLang program\n");
    console_write("  edit FILE, 写 FILE     edit until 'meowend'\n");
    console_write("  rm FILE, 删 FILE       delete a file\n");
    console_write("  clear, 清屏            clear the screen\n");
    console_write("  uptime, 时间           show ticks\n");
    console_write("  mem, 内存              heap usage\n");
    console_write("  reboot, 重启           reboot\n");
    console_write("  shutdown, 关机         power off / exit QEMU\n");
    console_write("Language examples / 语言例子:\n");
    console_write("  say \"hello\" meow      说 \"你好\" 喵\n");
    console_write("  let fish = 3 meow     记住 鱼 是 3 喵\n");
    console_write("  run fib.meow          跑 fib.meow\n");
}

static void cmd_about(void) {
    console_set_color(COLOR_CYAN);
    console_write("MeowOS 0.1 / 喵OS 0.1\n");
    console_set_color(COLOR_GREEN);
    console_write("  A tiny 32-bit x86 operating system written in freestanding C.\n");
    console_write("  一个用纯 C 写的 32 位小操作系统，壳子是喵言喵语喵。\n");
    console_write("  No libc, no external runtime, no third-party code in the kernel.\n");
    console_write("  Boot: Multiboot 1 (QEMU -kernel or GRUB).\n");
    console_write("  Build: gcc + binutils + make.\n");
}

static void cmd_ls(void) {
    fs_list();
}

static void cmd_cat(const char *name) {
    const char *data;
    if (name == NULL || *name == '\0') {
        console_write("usage: cat FILE / 看 文件名\n");
        return;
    }
    data = fs_read(name);
    if (data == NULL) {
        console_set_color(COLOR_RED);
        console_printf("喵？没有这个文件：%s\n", name);
        console_set_color(COLOR_GREEN);
        return;
    }
    console_write(data);
    if (fs_size(name) > 0 && data[fs_size(name) - 1] != '\n') {
        console_putc('\n');
    }
}

static void cmd_rm(const char *name) {
    if (name == NULL || *name == '\0') {
        console_write("usage: rm FILE / 删 文件名\n");
        return;
    }
    if (fs_delete(name)) {
        console_printf("deleted / 删掉了：%s\n", name);
    } else {
        console_printf("喵？没有这个文件：%s\n", name);
    }
}

static void cmd_edit(const char *name) {
    char buffer[EDIT_MAX + 1];
    u32 length = 0;
    char line[LINE_MAX];

    if (name == NULL || *name == '\0') {
        console_write("usage: edit FILE / 写 文件名\n");
        return;
    }
    console_printf("editing %s ; finish with 'meowend' / 输入 喵完 结束喵\n", name);

    for (;;) {
        input_readline(line, sizeof(line), "  | ");
        if (kstrcmp(line, "meowend") == 0 || kstrcmp(line, "喵完") == 0 ||
            kstrcmp(line, "END") == 0 || kstrcmp(line, ".") == 0) {
            break;
        }
        {
            u32 n = kstrlen(line);
            if (length + n + 1 < EDIT_MAX) {
                kmemcpy(buffer + length, line, n);
                length += n;
                buffer[length++] = '\n';
            } else {
                console_write("喵！文件太长了喵。\n");
            }
        }
    }
    buffer[length] = '\0';
    if (fs_write(name, buffer, length)) {
        console_printf("saved %u bytes to %s\n", length, name);
    } else {
        console_write("喵！存不下了喵。\n");
    }
}

static void report_lang_result(LangResult result) {
    if (result == LANG_PARSE_ERROR) {
        console_set_color(COLOR_RED);
        console_printf("喵呜～ 语法错误（第 %d 行）：%s\n",
                       lang_error_line(), lang_error());
        console_set_color(COLOR_GREEN);
    } else if (result == LANG_RUNTIME_ERROR) {
        console_set_color(COLOR_RED);
        console_printf("喵呜～ 运行时错误（第 %d 行）：%s\n",
                       lang_error_line(), lang_error());
        console_set_color(COLOR_GREEN);
    } else if (result == LANG_NEED_MORE) {
        console_write("喵？代码块还没缩进完整喵。\n");
    }
}

static void run_language_source(const char *source, const char *origin) {
    report_lang_result(lang_run(source, origin));
}

static void cmd_run(const char *name) {
    const char *source;
    LangResult result;

    if (name == NULL || *name == '\0') {
        console_write("usage: run FILE / 跑 文件名\n");
        return;
    }
    source = fs_read(name);
    if (source == NULL) {
        console_printf("喵？没有这个文件：%s\n", name);
        return;
    }
    result = lang_run(source, name);
    report_lang_result(result);
}

static void cmd_uptime(void) {
    u32 ticks = timer_ticks();
    console_printf("uptime: %u ticks (%u.%02u s)\n",
                   ticks, ticks / 100u, ticks % 100u);
}

static void cmd_mem(void) {
    console_printf("heap: %u / %u bytes used (%u%%)\n",
                   heap_used(), heap_total(),
                   heap_total() == 0 ? 0 : (heap_used() * 100u) / heap_total());
}

static void cmd_reboot(void) {
    console_write("rebooting... / 重启喵...\n");
    timer_sleep_ms(100);
    outb(0x64, 0xFE);
    cli();
    for (;;) {
        hlt();
    }
}

static void cmd_shutdown(void) {
    console_write("shutting down... / 关机喵...\n");
    timer_sleep_ms(100);
    /* QEMU 的 ACPI 关机端口；真机上不支持就停在 hlt 喵。 */
    outw(0x604, 0x2000);
    outw(0xB004, 0x2000);
    cli();
    for (;;) {
        hlt();
    }
}

static void execute_line(char *line) {
    char original[LINE_MAX];
    char *args;
    char *command;
    int handled = 0;

    ktrim(line);
    if (line[0] == '\0') {
        return;
    }

    kstrncpy(original, line, sizeof(original) - 1);
    original[sizeof(original) - 1] = '\0';

    strip_terminator(line);
    if (line[0] == '\0') {
        return;
    }

    command = line;
    parse_command(line, &args);

    if (kstrcmp(command, "help") == 0 || kstrcmp(command, "帮助") == 0) {
        cmd_help();
        handled = 1;
    } else if (kstrcmp(command, "about") == 0 || kstrcmp(command, "关于") == 0) {
        cmd_about();
        handled = 1;
    } else if (kstrcmp(command, "ls") == 0 || kstrcmp(command, "列") == 0) {
        cmd_ls();
        handled = 1;
    } else if (kstrcmp(command, "cat") == 0 || kstrcmp(command, "看") == 0) {
        cmd_cat(args);
        handled = 1;
    } else if (kstrcmp(command, "rm") == 0 || kstrcmp(command, "删") == 0) {
        cmd_rm(args);
        handled = 1;
    } else if (kstrcmp(command, "edit") == 0 || kstrcmp(command, "写") == 0) {
        cmd_edit(args);
        handled = 1;
    } else if (kstrcmp(command, "run") == 0 || kstrcmp(command, "跑") == 0) {
        cmd_run(args);
        handled = 1;
    } else if (kstrcmp(command, "clear") == 0 || kstrcmp(command, "清屏") == 0) {
        console_clear();
        handled = 1;
    } else if (kstrcmp(command, "uptime") == 0 || kstrcmp(command, "时间") == 0) {
        cmd_uptime();
        handled = 1;
    } else if (kstrcmp(command, "mem") == 0 || kstrcmp(command, "内存") == 0) {
        cmd_mem();
        handled = 1;
    } else if (kstrcmp(command, "reboot") == 0 || kstrcmp(command, "重启") == 0) {
        cmd_reboot();
        handled = 1;
    } else if (kstrcmp(command, "shutdown") == 0 ||
               kstrcmp(command, "关机") == 0 ||
               kstrcmp(command, "halt") == 0) {
        cmd_shutdown();
        handled = 1;
    }

    if (!handled) {
        run_language_source(original, "<shell>");
    }
}

static int bracket_delta(const char *line) {
    int depth = 0;
    char quote = 0;
    int i = 0;
    while (line[i] != '\0') {
        char c = line[i];
        if (quote != 0) {
            if (c == '\\' && line[i + 1] != '\0') {
                i += 2;
                continue;
            }
            if (c == quote) {
                quote = 0;
            }
        } else if (c == '\'' || c == '"') {
            quote = c;
        } else if (c == '#') {
            break;
        } else if (c == '(' || c == '[' || c == '{') {
            depth++;
        } else if (c == ')' || c == ']' || c == '}') {
            depth--;
        }
        i++;
    }
    return depth;
}

static int append_source_line(char *source, u32 *used, u32 capacity, const char *line) {
    u32 n = kstrlen(line);
    if (*used + n + 2 > capacity) {
        return 0;
    }
    kmemcpy(source + *used, line, n);
    *used += n;
    source[(*used)++] = '\n';
    source[*used] = '\0';
    return 1;
}

void shell_run(void) {
    char line[LINE_MAX];
    char source[8192];

    for (;;) {
        int length = input_readline(line, sizeof(line), "meow> ");
        if (length <= 0) {
            continue;
        }

        {
            int block = lang_is_block_start(line);
            int depth = bracket_delta(line);
            if (block || depth > 0) {
                u32 used = 0;
                source[0] = '\0';
                append_source_line(source, &used, sizeof(source), line);
                for (;;) {
                    int more = input_readline(line, sizeof(line), "  ... ");
                    if (more <= 0) {
                        break;
                    }
                    if (!append_source_line(source, &used, sizeof(source), line)) {
                        console_write("喵！这段代码太长啦喵。\n");
                        break;
                    }
                    depth += bracket_delta(line);
                    if (!block && depth <= 0) {
                        break;
                    }
                }
                if (source[0] != '\0') {
                    run_language_source(source, "<shell>");
                }
            } else {
                execute_line(line);
            }
        }
    }
}
