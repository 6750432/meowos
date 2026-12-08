#include "fwcfg.h"
#include "kstring.h"
#include "types.h"

#define FW_CFG_SELECT 0x510
#define FW_CFG_DATA   0x511
#define FW_CFG_FILE_DIR 0x19
#define FW_CFG_DMA 0x514
#define FW_CFG_DMA_READ 0x02
#define FW_CFG_DMA_ERROR 0x01

static u16 be16(const u8 *p) {
    return (u16)(((u16)p[0] << 8) | p[1]);
}

static u32 be32(const u8 *p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3];
}

void fw_cfg_select(u16 key) {
    outw(FW_CFG_SELECT, key);
}

u8 fw_cfg_read8(void) {
    return inb(FW_CFG_DATA);
}

int fw_cfg_find(const char *name, u16 *key, u32 *size) {
    u8 entry[64];
    u32 count, i;
    fw_cfg_select(FW_CFG_FILE_DIR);
    for (i = 0; i < 4; i++) entry[i] = fw_cfg_read8();
    count = be32(entry);
    for (i = 0; i < count; i++) {
        u32 j;
        for (j = 0; j < 64; j++) entry[j] = fw_cfg_read8();
        if (kstrcmp((const char *)entry + 8, name) == 0) {
            *size = be32(entry);
            *key = be16(entry + 4);
            fw_cfg_select(*key);
            return 1;
        }
    }
    return 0;
}

void fw_cfg_read_block(void *buf, u32 len) {
    __asm__ volatile("rep insb"
                     : "+D"(buf), "+c"(len)
                     : "d"((u16)FW_CFG_DATA)
                     : "memory");
}
