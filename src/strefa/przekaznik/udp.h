/* K1 przekaznik — the zone's datagrams (udp.c; 0.14.0 step 4, ADR 0071): what main.c calls. */
#ifndef K1_PRZEKAZNIK_UDP_H
#define K1_PRZEKAZNIK_UDP_H

#include <poll.h>

#define UDP_DESKRYPTORY 2

void udp_start(int tun);                  /* the card k1udp (its TUN descriptor from gosc) and K1's UDP port */
void udp_deskryptory(struct pollfd *p);   /* fills UDP_DESKRYPTORY entries (fd -1: nothing to wait for) */
void udp_obsluz(const struct pollfd *p);

#endif
