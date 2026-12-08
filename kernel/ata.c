#include "ata.h"
#include "types.h"

#define ATA_DATA   0x1F0
#define ATA_SECCOUNT 0x1F2
#define ATA_LBA0   0x1F3
#define ATA_LBA1   0x1F4
#define ATA_LBA2   0x1F5
#define ATA_DRIVE  0x1F6
#define ATA_STATUS 0x1F7
#define ATA_CMD    0x1F7
#define ATA_CTRL   0x3F6

static int present;

static void ata_delay(void) {
    inb(ATA_STATUS); inb(ATA_STATUS); inb(ATA_STATUS); inb(ATA_STATUS);
}

static void ata_wait_ready(void) {
    u32 i;
    for (i = 0; i < 100000; i++) {
        if ((inb(ATA_STATUS) & 0x80) == 0) return;
    }
}

static int ata_wait(void) {
    u32 i;
    for (i = 0; i < 100000; i++) {
        u8 st = inb(ATA_STATUS);
        if (st & 0x01) return 0;
        if (!(st & 0x80) && (st & 0x08)) return 1;
    }
    return 0;
}

int ata_init(void) {
    u8 st;
    outb(ATA_CTRL, 0x02);
    outb(ATA_DRIVE, 0xF0); /* primary slave, LBA */
    ata_delay();
    st = inb(ATA_STATUS);
    if (st == 0 || st == 0xFF) return 0;
    present = 1;
    return 1;
}

int ata_read_sector(u32 lba, void *buf) {
    u16 *p = (u16 *)buf;
    u32 i;
    if (!present) return 0;
    outb(ATA_DRIVE, 0xF0 | ((lba >> 24) & 0x0F));
    outb(ATA_SECCOUNT, 1);
    outb(ATA_LBA0, (u8)lba);
    outb(ATA_LBA1, (u8)(lba >> 8));
    outb(ATA_LBA2, (u8)(lba >> 16));
    outb(ATA_CMD, 0x20);
    if (!ata_wait()) return 0;
    for (i = 0; i < 256; i++) p[i] = inw(ATA_DATA);
    return 1;
}

int ata_write_sector(u32 lba, const void *buf) {
    const u16 *p = (const u16 *)buf;
    u32 i;
    if (!present) return 0;
    outb(ATA_DRIVE, 0xF0 | ((lba >> 24) & 0x0F));
    outb(ATA_SECCOUNT, 1);
    outb(ATA_LBA0, (u8)lba);
    outb(ATA_LBA1, (u8)(lba >> 8));
    outb(ATA_LBA2, (u8)(lba >> 16));
    outb(ATA_CMD, 0x30);
    if (!ata_wait()) return 0;
    for (i = 0; i < 256; i++) outw(ATA_DATA, p[i]);
    outb(ATA_CMD, 0xE7); /* flush */
    ata_wait_ready();
    return 1;
}
