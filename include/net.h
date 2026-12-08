#ifndef MEOW_NET_H
#define MEOW_NET_H

#include "types.h"

int net_init(void);
int net_send(const void *data, u32 len);
int net_recv(void *buf, u32 max);
int udp_send(const void *data, u32 len);
int udp_recv(void *buf, u32 max);
void net_mac(u8 *out);

#endif
