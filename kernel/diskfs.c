#include "diskfs.h"
#include "ata.h"
#include "fs.h"
#include "kstring.h"
#include "types.h"

#define DISK_MAGIC "MEOWFS1"
#define DISK_FILES 32
#define DISK_TABLE_LBA 1
#define DISK_DATA_LBA 8
#define DISK_SECTORS 16384

typedef struct __attribute__((packed)) {
    char magic[8];
    u32 version;
    u32 total_sectors;
    u32 next_sector;
    u32 file_count;
    u8 reserved[488];
} DiskSuper;

typedef struct __attribute__((packed)) {
    char name[32];
    u32 start;
    u32 size;
    u32 used;
    u8 reserved[20];
} DiskEntry;

static DiskSuper super;
static DiskEntry entries[DISK_FILES];
static int ready;
static u8 sector[512];
static char filebuf[FS_DATA_MAX];

static int flush_meta(void) {
    int i;
    if (!ata_write_sector(0, &super)) return 0;
    for (i = 0; i < DISK_FILES; i += 8) {
        kmemcpy(sector, &entries[i], 8 * sizeof(DiskEntry));
        if (!ata_write_sector(DISK_TABLE_LBA + i / 8, sector)) return 0;
    }
    return 1;
}

void diskfs_format(void) {
    int i;
    kmemset(&super, 0, sizeof(super));
    kstrncpy(super.magic, DISK_MAGIC, 8);
    super.version = 1;
    super.total_sectors = DISK_SECTORS;
    super.next_sector = DISK_DATA_LBA;
    super.file_count = 0;
    kmemset(entries, 0, sizeof(entries));
    flush_meta();
    (void)i;
}

int diskfs_init(void) {
    int i, j;
    if (!ata_init()) return 0;
    if (!ata_read_sector(0, &super) || kstrncmp(super.magic, DISK_MAGIC, 7) != 0) {
        diskfs_format();
    } else {
        for (i = 0; i < DISK_FILES; i += 8) {
            if (!ata_read_sector(DISK_TABLE_LBA + i / 8, sector)) return 0;
            kmemcpy(&entries[i], sector, 8 * sizeof(DiskEntry));
        }
    }
    for (i = 0; i < DISK_FILES; i++) {
        if (!entries[i].used || entries[i].size >= FS_DATA_MAX || entries[i].name[31] != '\0') continue;
        for (j = 0; j < (int)entries[i].size; j++) {
            u32 lba = entries[i].start + j / 512;
            if ((j % 512) == 0 && !ata_read_sector(lba, sector)) break;
            filebuf[j] = (char)sector[j % 512];
        }
        if (j == (int)entries[i].size) {
            filebuf[j] = '\0';
            fs_write(entries[i].name, filebuf, entries[i].size);
        }
    }
    ready = 1;
    return 1;
}

int diskfs_ready(void) { return ready; }

static int find_entry(const char *name) {
    int i;
    for (i = 0; i < DISK_FILES; i++) {
        if (entries[i].used && kstrcmp(entries[i].name, name) == 0) return i;
    }
    return -1;
}

int diskfs_sync_file(const char *name, const char *data, u32 len) {
    int i, e;
    u32 sectors, s;
    if (!ready || len >= FS_DATA_MAX || kstrlen(name) >= 32) return 0;
    e = find_entry(name);
    if (e < 0) {
        for (i = 0; i < DISK_FILES; i++) if (!entries[i].used) { e = i; break; }
        if (e < 0) return 0;
        entries[e].used = 1;
        kstrncpy(entries[e].name, name, 31);
        entries[e].name[31] = '\0';
        entries[e].start = super.next_sector;
        super.file_count++;
    }
    sectors = (len + 511) / 512;
    if (entries[e].start + sectors > DISK_SECTORS) return 0;
    for (s = 0; s < sectors; s++) {
        u32 n = len - s * 512;
        if (n > 512) n = 512;
        kmemset(sector, 0, 512);
        kmemcpy(sector, data + s * 512, n);
        if (!ata_write_sector(entries[e].start + s, sector)) return 0;
    }
    entries[e].size = len;
    super.next_sector = entries[e].start + sectors;
    return flush_meta();
}

int diskfs_delete_file(const char *name) {
    int e;
    if (!ready) return 0;
    e = find_entry(name);
    if (e < 0) return 0;
    entries[e].used = 0;
    entries[e].name[0] = '\0';
    entries[e].size = 0;
    if (super.file_count) super.file_count--;
    return flush_meta();
}
