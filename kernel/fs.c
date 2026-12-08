#include "fs.h"
#include "console.h"
#include "kstring.h"
#include "diskfs.h"

typedef struct {
    int used;
    char name[FS_NAME_MAX];
    char data[FS_DATA_MAX];
    u32 size;
} File;

static File files[FS_MAX_FILES];

static File *find_file(const char *name) {
    int i;
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used && kstrcmp(files[i].name, name) == 0) {
            return &files[i];
        }
    }
    return NULL;
}

int fs_write(const char *name, const char *data, u32 length) {
    File *file;
    int i;

    if (name == NULL || name[0] == '\0' || kstrlen(name) >= FS_NAME_MAX) {
        return 0;
    }
    if (length >= FS_DATA_MAX) {
        return 0;
    }

    file = find_file(name);
    if (file == NULL) {
        for (i = 0; i < FS_MAX_FILES; i++) {
            if (!files[i].used) {
                file = &files[i];
                file->used = 1;
                kstrncpy(file->name, name, FS_NAME_MAX - 1);
                file->name[FS_NAME_MAX - 1] = '\0';
                break;
            }
        }
    }
    if (file == NULL) {
        return 0;
    }

    kmemcpy(file->data, data, length);
    file->data[length] = '\0';
    file->size = length;
    if (diskfs_ready()) diskfs_sync_file(file->name, file->data, length);
    return 1;
}

int fs_exists(const char *name) {
    return find_file(name) != NULL;
}

const char *fs_read(const char *name) {
    File *file = find_file(name);
    return file == NULL ? NULL : file->data;
}

u32 fs_size(const char *name) {
    File *file = find_file(name);
    return file == NULL ? 0u : file->size;
}

int fs_delete(const char *name) {
    File *file = find_file(name);
    if (file == NULL) {
        return 0;
    }
    if (diskfs_ready()) diskfs_delete_file(file->name);
    file->used = 0;
    file->name[0] = '\0';
    file->size = 0;
    return 1;
}

void fs_list(void) {
    int i;
    int found = 0;
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used) {
            console_printf("  %s  (%u bytes)\n", files[i].name, files[i].size);
            found = 1;
        }
    }
    if (!found) {
        console_write("  (empty)\n");
    }
}

int fs_count(void) {
    int i;
    int count = 0;
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used) {
            count++;
        }
    }
    return count;
}

const char *fs_name_at(int index) {
    int i;
    int seen = 0;
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (files[i].used) {
            if (seen == index) {
                return files[i].name;
            }
            seen++;
        }
    }
    return NULL;
}

u32 fs_size_at(int index) {
    const char *name = fs_name_at(index);
    return name == NULL ? 0u : fs_size(name);
}

static int fs_write_str(const char *name, const char *data) {
    return fs_write(name, data, kstrlen(data));
}

void fs_init(void) {
    int i;
    for (i = 0; i < FS_MAX_FILES; i++) {
        files[i].used = 0;
        files[i].name[0] = '\0';
        files[i].size = 0;
    }

    fs_write_str("hello.meow",
                 "say \"MeowOS says hello!\" meow\n"
                 "say \"This program is stored in the RAM filesystem.\" meow\n");
    fs_write_str("fib.meow",
                 "fn fib(n) meow\n"
                 "    if n <= 1 meow\n"
                 "        return n meow\n"
                 "    return fib(n-1) + fib(n-2) meow\n"
                 "\n"
                 "repeat 10 times meow\n"
                 "    say \"fib(\", i, \") = \", fib(i) meow\n");
    fs_write_str("fizzbuzz.meow",
                 "repeat 30 times meow\n"
                 "    if i % 15 == 0 meow\n"
                 "        say \"MeowPurr\" meow\n"
                 "    else if i % 3 == 0 meow\n"
                 "        say \"Meow\" meow\n"
                 "    else if i % 5 == 0 meow\n"
                 "        say \"Purr\" meow\n"
                 "    else meow\n"
                 "        say i meow\n");
    fs_write_str("cats.meow",
                 "let cats = [\n"
                 "    {\"name\": \"Mimi\", \"age\": 3},\n"
                 "    {\"name\": \"Daju\", \"age\": 5}\n"
                 "] meow\n"
                 "\n"
                 "fn greet(cat) meow\n"
                 "    return \"I am \" + cat[\"name\"] + \", \" + str(cat[\"age\"]) + \" years old.\" meow\n"
                 "\n"
                 "for cat in cats meow\n"
                 "    say greet(cat) meow\n"
                 "\n"
                 "say \"Average age: \" + str((cats[0][\"age\"] + cats[1][\"age\"]) / 2) meow\n");
    fs_write_str("喵语.meow",
                 "说 \"喵～ 你好，喵OS！\" 喵\n"
                 "记住 鱼 是 3 喵\n"
                 "说 \"我有{鱼}条鱼喵\" 喵\n");
    fs_write_str("readme.txt",
                 "MeowOS 0.9 - a minimal live distribution\n"
                 "A tiny pure-C operating system with a MeowLang shell.\n"
                 "Try: ls, cat hello.meow, run fib.meow, pkg, help\n"
                 "Tools: cp, mv, wc, head, grep, echo, df\n"
                 "Programs: fib.meow, fizzbuzz.meow, cats.meow, 喵语.meow\n"
                 "Chinese: 列, 看 hello.meow, 跑 hello.meow, 帮助\n");
}
