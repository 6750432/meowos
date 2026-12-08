#include "pkg.h"
#include "console.h"
#include "fs.h"
#include "kstring.h"

/* 喵OS 的最小“可选包”目录喵。
 * 包就是一段 .meow 源码，安装 = 写进 RAM 文件系统，重启会忘喵。 */

typedef struct {
    const char *name;
    const char *description;
    const char *source;
} Package;

static const Package packages[] = {
    {
        "guess",
        "number guessing game",
        "let answer = random(1, 100) meow\n"
        "say \"Guess a number from 1 to 100\" meow\n"
        "while true meow\n"
        "    let text = input(\"? \") meow\n"
        "    if text == nil meow\n"
        "        break meow\n"
        "    let n = int(text) meow\n"
        "    if n < answer meow\n"
        "        say \"bigger\" meow\n"
        "    else if n > answer meow\n"
        "        say \"smaller\" meow\n"
        "    else meow\n"
        "        say \"correct!\" meow\n"
        "        break meow\n"
    },
    {
        "sort",
        "bubble-sort a list",
        "let xs = [5, 3, 8, 1, 9, 2] meow\n"
        "let n = len(xs) meow\n"
        "repeat n times meow\n"
        "    let j = 1 meow\n"
        "    while j < n meow\n"
        "        if xs[j-1] > xs[j] meow\n"
        "            let t = xs[j-1] meow\n"
        "            xs[j-1] = xs[j] meow\n"
        "            xs[j] = t meow\n"
        "        j = j + 1 meow\n"
        "say xs meow\n"
    },
    {
        "primes",
        "print primes up to 30",
        "let n = 2 meow\n"
        "while n <= 30 meow\n"
        "    let is_prime = true meow\n"
        "    let d = 2 meow\n"
        "    while d * d <= n meow\n"
        "        if n % d == 0 meow\n"
        "            is_prime = false meow\n"
        "            break meow\n"
        "        d = d + 1 meow\n"
        "    if is_prime meow\n"
        "        say n meow\n"
        "    n = n + 1 meow\n"
    },
    {
        "cat",
        "ASCII cat",
        "say \" /\\\\_/\\\\\" meow\n"
        "say \"( o.o )\" meow\n"
        "say \" > ^ <\" meow\n"
        "say \"meow!\" meow\n"
    },
    {NULL, NULL, NULL}
};

static const Package *find_package(const char *name) {
    int i;
    for (i = 0; packages[i].name != NULL; i++) {
        if (kstrcmp(packages[i].name, name) == 0) {
            return &packages[i];
        }
    }
    return NULL;
}

static void package_filename(const char *name, char *out, u32 size) {
    ksnprintf(out, size, "%s.meow", name);
}

static void pkg_list(void) {
    int i;
    console_write("MeowOS packages / 可选喵包:\n");
    for (i = 0; packages[i].name != NULL; i++) {
        char file[FS_NAME_MAX];
        package_filename(packages[i].name, file, sizeof(file));
        console_printf("  %s  -  %s%s\n",
                       packages[i].name,
                       packages[i].description,
                       fs_exists(file) ? " [installed]" : "");
    }
    console_write("install with: pkg install NAME / 包 装 NAME\n");
}

static void pkg_install(const char *name) {
    const Package *pkg = find_package(name);
    char file[FS_NAME_MAX];
    if (pkg == NULL) {
        console_printf("喵？没有这个包：%s\n", name);
        return;
    }
    package_filename(pkg->name, file, sizeof(file));
    if (!fs_write(file, pkg->source, kstrlen(pkg->source))) {
        console_write("喵！装不下了喵。\n");
        return;
    }
    console_printf("installed %s -> %s\n", pkg->name, file);
    console_printf("run: run %s\n", file);
}

static void pkg_remove(const char *name) {
    char file[FS_NAME_MAX];
    if (name == NULL || *name == '\0') {
        console_write("usage: pkg remove NAME\n");
        return;
    }
    package_filename(name, file, sizeof(file));
    if (fs_delete(file)) {
        console_printf("removed %s\n", file);
    } else {
        console_printf("喵？没有装这个包：%s\n", name);
    }
}

void pkg_command(const char *args) {
    char buffer[128];
    char *sub;
    char *name;

    if (args == NULL) {
        pkg_list();
        return;
    }
    kstrncpy(buffer, args, sizeof(buffer) - 1);
    buffer[sizeof(buffer) - 1] = '\0';
    ktrim(buffer);
    if (buffer[0] == '\0' || kstrcmp(buffer, "list") == 0 ||
        kstrcmp(buffer, "列") == 0) {
        pkg_list();
        return;
    }

    sub = buffer;
    name = buffer;
    while (*name != '\0' && *name != ' ' && *name != '\t') name++;
    if (*name != '\0') {
        *name++ = '\0';
        while (*name == ' ' || *name == '\t') name++;
    }
    ktrim(name);

    if (kstrcmp(sub, "install") == 0 || kstrcmp(sub, "装") == 0) {
        pkg_install(name);
    } else if (kstrcmp(sub, "remove") == 0 || kstrcmp(sub, "删") == 0) {
        pkg_remove(name);
    } else if (kstrcmp(sub, "list") == 0 || kstrcmp(sub, "列") == 0) {
        pkg_list();
    } else {
        console_write("usage: pkg [list|install NAME|remove NAME]\n");
    }
}
