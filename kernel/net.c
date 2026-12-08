#include "net.h"
#include "kstring.h"
#include "timer.h"
#include "types.h"

#define RTL_IDR0   0x00
#define RTL_TSD0   0x10
#define RTL_TSAD0  0x20
#define RTL_RBSTART 0x30
#define RTL_CR     0x37
#define RTL_CAPR   0x38
#define RTL_CBR    0x3A
#define RTL_IMR    0x3C
#define RTL_RCR    0x44

#define PCI_ADDR 0xCF8
#define PCI_DATA 0xCFC

static u16 io;
static u8 mac[6];
static u8 gateway_mac[6];
#ifndef NET_HOST_0
#define NET_HOST_0 10
#define NET_HOST_1 0
#define NET_HOST_2 2
#define NET_HOST_3 2
#endif
static const u8 host_ip[4] = {NET_HOST_0, NET_HOST_1, NET_HOST_2, NET_HOST_3};
static u8 rx_ring[65536 + 16] __attribute__((aligned(65536)));
static u8 tx_buf[4][1600] __attribute__((aligned(4)));
static u32 tx_index;
static int ready;

static u32 pci_read(u8 slot, u8 off) {
    outl(PCI_ADDR, 0x80000000u | ((u32)slot << 11) | (off & 0xFC));
    return inl(PCI_DATA);
}

static void pci_write(u8 slot, u8 off, u32 value) {
    outl(PCI_ADDR, 0x80000000u | ((u32)slot << 11) | (off & 0xFC));
    outl(PCI_DATA, value);
}

static u16 ip_checksum(const void *data, u32 len) {
    const u16 *p = (const u16 *)data;
    u32 sum = 0;
    while (len > 1) { sum += *p++; len -= 2; }
    if (len) sum += *(const u8 *)p;
    while (sum >> 16) sum = (sum & 0xFFFF) + (sum >> 16);
    return (u16)~sum;
}

int net_init(void) {
    u8 slot;
    u32 bar, cmd;
    int i;

    for (slot = 0; slot < 32; slot++) {
        u32 dev = pci_read(slot, 0);
        if (dev == 0xFFFFFFFFu) continue;
        if ((dev & 0xFFFFu) == 0x10ECu && ((dev >> 16) == 0x8139u)) {
            bar = pci_read(slot, 0x10) & 0xFFFFFFFCu;
            cmd = pci_read(slot, 0x04);
            pci_write(slot, 0x04, cmd | 0x5); /* I/O + bus master */
            io = (u16)bar;
            break;
        }
    }
    if (slot == 32 || io == 0) return 0;

    outb(io + RTL_CR, 0x10);
    for (i = 0; i < 100000 && (inb(io + RTL_CR) & 0x10); i++) {}
    outb(io + RTL_CR, 0x00);

    for (i = 0; i < 6; i++) mac[i] = inb(io + RTL_IDR0 + i);
    outl(io + RTL_RBSTART, (u32)rx_ring);
    outw(io + RTL_CAPR, 0);
    outw(io + RTL_IMR, 0);
    outl(io + RTL_RCR, 0x0000000F | (3u << 11));
    outb(io + RTL_CR, 0x0C); /* RX + TX enable */
    ready = 1;
    return 1;
}

void net_mac(u8 *out) {
    int i;
    for (i = 0; i < 6; i++) out[i] = mac[i];
}

int net_send(const void *data, u32 len) {
    u32 i, guard = 0;
    if (!ready || len > 1600) return 0;
    i = tx_index++ & 3;
    kmemcpy(tx_buf[i], data, len);
    if (len < 60) { kmemset(tx_buf[i] + len, 0, 60 - len); len = 60; }
    outl(io + RTL_TSAD0 + i * 4, (u32)tx_buf[i]);
    outl(io + RTL_TSD0 + i * 4, len);
    while (!(inl(io + RTL_TSD0 + i * 4) & 0x8000u) && guard++ < 1000000u) {}
    return 1;
}

int net_recv(void *buf, u32 max) {
    for (;;) {
        u16 capr, cbr, len, status;
        u8 *p;
        u32 n;
        if (!ready) return -1;
        capr = inw(io + RTL_CAPR);
        cbr = inw(io + RTL_CBR);
        if (capr == cbr) return -1;
        p = rx_ring + capr;
        status = *(u16 *)p;
        len = *(u16 *)(p + 2);
        if (len < 4 || len > 1600 + 4 || !(status & 1)) {
            outw(io + RTL_CAPR, (u16)((capr + 4) & 0xFFFF));
            continue;
        }
        n = len - 4;
        outw(io + RTL_CAPR, (u16)((capr + len + 4 + 3) & ~3));

        /* 回应 QEMU user-net 对 guest IP 的 ARP 请求喵。 */
        if (n >= 42 && p[4 + 12] == 0x08 && p[4 + 13] == 0x06 &&
            p[4 + 20] == 0x00 && p[4 + 21] == 0x01 &&
            p[4 + 38] == 10 && p[4 + 39] == 0 && p[4 + 40] == 2 && p[4 + 41] == 15) {
            u8 r[42];
            kmemset(r, 0, sizeof(r));
            kmemcpy(r, p + 4 + 22, 6);
            kmemcpy(r + 6, mac, 6);
            r[12] = 0x08; r[13] = 0x06;
            r[14] = 0x00; r[15] = 0x01;
            r[16] = 0x08; r[17] = 0x00;
            r[18] = 6; r[19] = 4; r[20] = 0; r[21] = 2;
            kmemcpy(r + 22, mac, 6);
            r[28] = 10; r[29] = 0; r[30] = 2; r[31] = 15;
            kmemcpy(r + 32, p + 4 + 22, 6);
            kmemcpy(r + 38, p + 4 + 28, 4);
            net_send(r, 42);
            continue;
        }

        if (n > max) n = max;
        kmemcpy(buf, p + 4, n);
        return (int)n;
    }
}

static int arp_resolve(void) {
    u8 pkt[42];
    u8 in[1600];
    int i, n;
    if (gateway_mac[0] | gateway_mac[1] | gateway_mac[2] |
        gateway_mac[3] | gateway_mac[4] | gateway_mac[5]) return 1;
    kmemset(pkt, 0, sizeof(pkt));
    kmemset(pkt, 0xFF, 6);
    kmemcpy(pkt + 6, mac, 6);
    pkt[12] = 0x08; pkt[13] = 0x06;
    pkt[14] = 0x00; pkt[15] = 0x01;
    pkt[16] = 0x08; pkt[17] = 0x00;
    pkt[18] = 6; pkt[19] = 4; pkt[20] = 0; pkt[21] = 1;
    kmemcpy(pkt + 22, mac, 6);
    pkt[28] = 10; pkt[29] = 0; pkt[30] = 2; pkt[31] = 15;
    pkt[38] = 10; pkt[39] = 0; pkt[40] = 2; pkt[41] = 2;
    net_send(pkt, 42);
    for (i = 0; i < 20000; i++) {
        n = net_recv(in, sizeof(in));
        if (n >= 42 && in[12] == 0x08 && in[13] == 0x06 &&
            in[20] == 0x00 && in[21] == 0x02 &&
            in[28] == 10 && in[29] == 0 && in[30] == 2 && in[31] == 2) {
            kmemcpy(gateway_mac, in + 22, 6);
            return 1;
        }
    }
    return 0;
}

int udp_send(const void *data, u32 len) {
    u8 pkt[1600];
    u32 total;
    u16 csum;
    if (len > 1400 || !arp_resolve()) return 0;
    kmemset(pkt, 0, 14 + 20 + 8);
    kmemcpy(pkt, gateway_mac, 6);
    kmemcpy(pkt + 6, mac, 6);
    pkt[12] = 0x08; pkt[13] = 0x00;
    pkt[14] = 0x45;
    total = 20 + 8 + len;
    pkt[16] = (u8)(total >> 8); pkt[17] = (u8)total;
    pkt[18] = 0x12; pkt[19] = 0x34;
    pkt[22] = 64; pkt[23] = 17;
    pkt[26] = 10; pkt[27] = 0; pkt[28] = 2; pkt[29] = 15;
    pkt[30] = host_ip[0]; pkt[31] = host_ip[1];
    pkt[32] = host_ip[2]; pkt[33] = host_ip[3];
    csum = ip_checksum(pkt + 14, 20);
    pkt[24] = (u8)(csum >> 8); pkt[25] = (u8)csum;
    pkt[34] = 0x30; pkt[35] = 0x39; /* 12345 */
    pkt[36] = 0x04; pkt[37] = 0xD2; /* 1234 */
    pkt[38] = (u8)((len + 8) >> 8); pkt[39] = (u8)(len + 8);
    kmemcpy(pkt + 42, data, len);
    return net_send(pkt, total + 14);
}

int udp_recv(void *buf, u32 max) {
    u8 pkt[1600];
    int n;
    while ((n = net_recv(pkt, sizeof(pkt))) >= 0) {
        u32 ihl;
        u16 dport, ulen;
        u32 off;
        if (n < 42 || pkt[12] != 0x08 || pkt[13] != 0x00 || pkt[23] != 17) continue;
        ihl = (pkt[14] & 0x0F) * 4;
        if (ihl < 20) continue;
        off = 14 + ihl;
        dport = (u16)((pkt[off + 2] << 8) | pkt[off + 3]);
        if (dport != 12345) continue;
        ulen = (u16)((pkt[off + 4] << 8) | pkt[off + 5]);
        if (ulen < 8 || off + ulen > (u32)n) continue;
        ulen -= 8;
        if (ulen > max) ulen = max;
        kmemcpy(buf, pkt + off + 8, ulen);
        return (int)ulen;
    }
    return -1;
}
