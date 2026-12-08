#include "video.h"
#include "console.h"
#include "keyboard.h"
#include "fwcfg.h"
#include "heap.h"
#include "timer.h"
#include "net.h"
#include "audio.h"
#include "kstring.h"
#include "types.h"

#define VBE_INDEX 0x1CE
#define VBE_DATA  0x1CF

#define VBE_ID       0
#define VBE_XRES     1
#define VBE_YRES     2
#define VBE_BPP      3
#define VBE_ENABLE   4
#define VBE_VIRT_W   6
#define VBE_VIRT_H   7

#define VBE_DISABLED 0x00
#define VBE_ENABLED  0x01
#define VBE_LFB      0x40

static u32 fb_addr;
static u32 fb_w;
static u32 fb_h;

static void vbe_write(u16 index, u16 value) {
    outw(VBE_INDEX, index);
    outw(VBE_DATA, value);
}

static u16 vbe_read(u16 index) {
    outw(VBE_INDEX, index);
    return inw(VBE_DATA);
}

static u32 pci_read(u8 bus, u8 slot, u8 func, u8 off) {
    outl(0xCF8, 0x80000000u | ((u32)bus << 16) | ((u32)slot << 11) |
               ((u32)func << 8) | (off & 0xFC));
    return inl(0xCFC);
}

static u32 find_vga_lfb(void) {
    u8 slot;
    for (slot = 0; slot < 32; slot++) {
        u32 id = pci_read(0, slot, 0, 0);
        if (id == 0xFFFFFFFFu) continue;
        if ((id & 0xFFFFu) == 0x1234u && ((id >> 16) == 0x1111u)) {
            u32 bar = pci_read(0, slot, 0, 0x10) & 0xFFFFFFF0u;
            if (bar != 0) return bar;
        }
    }
    return 0;
}

int video_init(void) {
    u16 id;

    fb_addr = find_vga_lfb();
    if (fb_addr == 0) {
        console_write("video: QEMU stdvga not found\n");
        return 0;
    }
    id = vbe_read(VBE_ID);
    if ((id & 0xFF00u) != 0xB000u) {
        console_printf("video: no Bochs VBE (id=%x)\n", id);
        return 0;
    }

    vbe_write(VBE_ENABLE, VBE_DISABLED);
    vbe_write(VBE_XRES, 640);
    vbe_write(VBE_YRES, 480);
    vbe_write(VBE_BPP, 32);
    vbe_write(VBE_VIRT_W, 640);
    vbe_write(VBE_VIRT_H, 480);
    vbe_write(VBE_ENABLE, VBE_ENABLED | VBE_LFB);

    if (vbe_read(VBE_XRES) != 640 || vbe_read(VBE_YRES) != 480 ||
        vbe_read(VBE_BPP) != 32) {
        console_write("video: mode set failed\n");
        vbe_write(VBE_ENABLE, VBE_DISABLED);
        return 0;
    }
    fb_w = 640;
    fb_h = 480;
    return 1;
}

u32 video_framebuffer(void) { return fb_addr; }
u32 video_width(void) { return fb_w; }
u32 video_height(void) { return fb_h; }
u32 video_pitch(void) { return fb_w * 4; }

static void video_pattern(void) {
    volatile u32 *fb = (volatile u32 *)fb_addr;
    u32 x, y;
    for (y = 0; y < fb_h; y++) {
        for (x = 0; x < fb_w; x++) {
            u32 r = (x * 255u) / fb_w;
            u32 g = (y * 255u) / fb_h;
            u32 b = ((x + y) * 255u) / (fb_w + fb_h);
            fb[y * fb_w + x] = (r << 16) | (g << 8) | b;
        }
    }
}

void video_test(void) {
    console_write("video: entering 640x480x32, press any key to return\n");
    if (!video_init()) return;
    video_pattern();
    while (keyboard_getchar() < 0) {
        hlt();
    }
    console_clear();
    console_write("video: back to shell\n");
}

static u16 le16(const u8 *p) {
    return (u16)((u16)p[0] | ((u16)p[1] << 8));
}

static u32 le32(const u8 *p) {
    return (u32)p[0] | ((u32)p[1] << 8) | ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void clear_screen(void) {
    volatile u32 *p = (volatile u32 *)fb_addr;
    u32 i;
    for (i = 0; i < fb_w * fb_h; i++) p[i] = 0x000000;
}

static void draw_rgb332(const u8 *src, u32 w, u32 h, u32 y0) {
    volatile u32 *fb = (volatile u32 *)fb_addr;
    u32 x, y, scale = fb_w / w;
    if (scale == 0) scale = 1;
    for (y = 0; y < h * scale; y++) {
        u32 src_y = y / scale;
        volatile u32 *row = fb + (y0 + y) * fb_w;
        for (x = 0; x < w * scale; x++) {
            u8 c = src[src_y * w + x / scale];
            u32 r = (c >> 5) & 7;
            u32 g = (c >> 2) & 7;
            u32 b = c & 3;
            row[x] = ((r * 255 / 7) << 16) | ((g * 255 / 7) << 8) | (b * 255 / 3);
        }
    }
}

static void draw_title(const char *s);

int video_play_fw_cfg(void) {
    u8 hdr[32];
    u16 key;
    u32 size;
    u32 width, height, frames, frame_size, fps;
    u32 audio_rate = 0, audio_size = 0;
    u8 *frame = NULL;
    u8 *audio = NULL;
    u32 i, start;
    int version;

    if (!video_init()) return 0;
    fb_addr = video_framebuffer();
    fb_w = video_width();
    fb_h = video_height();

    if (!fw_cfg_find("opt/meow/video", &key, &size)) {
        console_clear();
        console_write("play: no fw_cfg video; pass -fw_cfg name=opt/meow/video,file=...\n");
        return 0;
    }
    fw_cfg_read_block(hdr, 4);
    if (hdr[0] != 'M' || hdr[1] != 'W' || hdr[2] != 'V') {
        console_write("play: bad MWV magic\n");
        return 0;
    }
    version = hdr[3] - '0';
    if (version == 1) {
        fw_cfg_read_block(hdr + 4, 16);
    } else if (version == 2) {
        fw_cfg_read_block(hdr + 4, 28);
        audio_rate = le32(hdr + 20);
        audio_size = le32(hdr + 24);
    } else {
        console_write("play: unsupported MWV version\n");
        return 0;
    }
    width = le16(hdr + 4);
    height = le16(hdr + 6);
    fps = hdr[8];
    frame_size = le32(hdr + 12);
    frames = le32(hdr + 16);
    if (hdr[9] != 0 || width == 0 || height == 0 || width > 320 || height > 200 ||
        frame_size != width * height || fps < 1 || fps > 60 || frames == 0) {
        console_write("play: bad MWV header\n");
        return 0;
    }
    frame = (u8 *)kmalloc(frame_size);
    if (frame == NULL) {
        console_write("play: out of memory\n");
        return 0;
    }
    if (audio_size > 0 && audio_size <= 65535) {
        audio = (u8 *)kmalloc(audio_size);
        if (audio != NULL) {
            fw_cfg_read_block(audio, audio_size);
            audio_play(audio, audio_size, audio_rate);
        }
    }

    clear_screen();
    draw_title("MeowTube LOCAL");
    start = timer_ticks();
    for (i = 0; i < frames; i++) {
        u32 target;
        fw_cfg_read_block(frame, frame_size);
        draw_rgb332(frame, width, height,
                    (fb_h - height * (fb_w / width)) / 2);
        target = start + ((i + 1) * 100u) / fps;
        while (timer_ticks() < target) {
            int c = keyboard_getchar();
            if (c == 27) { i = frames; break; }
            if (c == ' ') {
                while (keyboard_getchar() < 0) hlt();
            }
            hlt();
        }
    }
    audio_stop();
    if (audio != NULL) kfree(audio);
    kfree(frame);
    console_clear();
    console_printf("play: done (%u frames, %ux%u @ %u fps%s)\n",
                   frames, width, height, fps, audio != NULL ? ", audio" : "");
    return 1;
}

static void draw_title(const char *s) {
    volatile u32 *fb = (volatile u32 *)fb_addr;
    const u8 *font = (const u8 *)0x4000;
    u32 x, y, i;
    for (y = 0; y < 60; y++)
        for (x = 0; x < fb_w; x++) fb[y * fb_w + x] = 0;
    for (i = 0; s[i] && i < 40; i++) {
        const u8 *g = font + (u8)s[i] * 16;
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 8; x++) {
                if (g[y] & (0x80u >> x))
                    fb[(16 + y) * fb_w + 8 + i * 8 + x] = 0xE0B7FF;
            }
        }
    }
}

int video_netplay(void) {
    u8 meta[32];
    u8 pkt[1600];
    u8 *frame;
    u8 got[64];
    char title[41];
    u32 width, height, frame_size, frames, fps, current = 0, count = 0, total = 0;
    u32 last_packet = 0;
    u32 start;
    int n;
    static const u8 hello[] = "MEOWHELLO";

    if (!net_init()) {
        console_write("netplay: RTL8139 not found\n");
        return 0;
    }
    {
        int hs = udp_send(hello, sizeof(hello) - 1);
        console_printf("netplay: hello=%d\n", hs);
    }
    start = timer_ticks();
    title[0] = '\0';
    for (;;) {
        n = udp_recv(meta, sizeof(meta));
        if (n >= 20 && meta[0] == 'M' && meta[1] == 'B' && meta[2] == 'M' &&
            (meta[3] == '1' || meta[3] == '2')) break;
        if (timer_ticks() - start > 1000) break;
    }
    if (n < 20 || meta[0] != 'M') {
        console_write("netplay: no host bridge (start tools/netbridge.py)\n");
        return 0;
    }
    width = le16(meta + 4); height = le16(meta + 6);
    fps = meta[8]; frame_size = le32(meta + 12); frames = le32(meta + 16);
    if (meta[3] == '2' && n >= 22) {
        u32 tl = le16(meta + 20);
        if (tl > 40) tl = 40;
        kmemcpy(title, meta + 22, tl); title[tl] = '\0';
    }
    if (width == 0 || width > 320 || height == 0 || height > 200 ||
        frame_size != width * height || fps == 0) {
        console_write("netplay: bad meta\n");
        return 0;
    }
    frame = (u8 *)kmalloc(frame_size);
    if (frame == NULL) { console_write("netplay: oom\n"); return 0; }
    kmemset(got, 0, sizeof(got));
    clear_screen();
    draw_title(title[0] ? title : "MeowTube NETPLAY");
    start = timer_ticks();
    last_packet = timer_ticks();
    while (frames == 0 || current < frames) {
        n = udp_recv(pkt, sizeof(pkt));
        if (n >= 20 && pkt[0] == 'M' && pkt[1] == 'B' && pkt[2] == 'M' && pkt[3] == '1') {
            width = le16(pkt + 4); height = le16(pkt + 6);
            frame_size = le32(pkt + 12); frames = le32(pkt + 16);
            current = 0; count = 0; total = 0; kmemset(got, 0, sizeof(got));
            last_packet = timer_ticks();
            continue;
        }
        if (n >= 22 && pkt[0] == 'M' && pkt[1] == 'B' && pkt[2] == 'M' && pkt[3] == '2') {
            u32 tl = le16(pkt + 20);
            if (tl > 40) tl = 40;
            kmemcpy(title, pkt + 22, tl); title[tl] = '\0';
            width = le16(pkt + 4); height = le16(pkt + 6);
            frame_size = le32(pkt + 12); frames = le32(pkt + 16);
            current = 0; count = 0; total = 0; kmemset(got, 0, sizeof(got));
            draw_title(title);
            last_packet = timer_ticks();
            continue;
        }
        if (n >= 12 && pkt[0] == 'M' && pkt[1] == 'B' && pkt[2] == 'P' && pkt[3] == '1') {
            u32 fid = le16(pkt + 4), idx = le16(pkt + 6), tot = le16(pkt + 8), len = le16(pkt + 10);
            if (fid != current || total == 0) {
                current = fid; count = 0; total = tot;
                kmemset(got, 0, sizeof(got));
            }
            if (tot <= 64 && idx < tot && len <= 1188 && !got[idx]) {
                kmemcpy(frame + idx * 1188, pkt + 12, len);
                got[idx] = 1; count++;
            }
            if (total && count == total) {
                draw_rgb332(frame, width, height, (fb_h - height * (fb_w / width)) / 2);
                current++;
                count = 0;
                kmemset(got, 0, sizeof(got));
                total = 0;
            }
        }
        if (n >= 0) last_packet = timer_ticks();
        if (keyboard_getchar() == 27) break;
        if (timer_ticks() - start > 3000 && current == 0) break;
        if (current > 0 && timer_ticks() - last_packet > 500) break;
    }
    kfree(frame);
    console_clear();
    console_printf("netplay: done (%u/%u frames)\n", current, frames);
    return 1;
}
