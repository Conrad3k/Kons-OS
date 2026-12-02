/* K1 przekaznik — the packets of the zone's card k1udp (0.14.0 step 4, ADR 0071): IPv4 as the zone's kernel writes it
 * into the TUN device (no extra header: IFF_NO_PI) and as the relay gives it back. Only UDP goes out of the zone this
 * way; everything else (TCP: programs go through the relay's SOCKS5 or HTTP port, ICMP, fragments, IP options) is not
 * passed: TCP and other protocols get "communication administratively prohibited" at once (pakiet_icmp_odmowa — the
 * program sees an error, not a wait), malformed packets and fragments are dropped. Pure: tested on the host
 * (test_pakiety) and fuzzed (fuzz_pakiety); the packets come from the zone's kernel, but whatever the zone writes
 * is checked as if hostile. */
#ifndef K1_PAKIETY_H
#define K1_PAKIETY_H

#include <stddef.h>
#include <stdint.h>

#define PAKIET_ADRES_GOSCIA 0x64400002u /* 100.64.0.2: the zone's address on k1udp (it never leaves the zone) */
#define PAKIET_ICMP_MAKS (20 + 8 + 60 + 8) /* our ICMP error: its headers, the packet's header (with options) and 8 bytes */

struct pakiet_udp {
    uint32_t zrodlo, cel;        /* IPv4 as numbers */
    uint16_t port_zrodla, port_celu;
    const uint8_t *dane;         /* in the packet */
    uint16_t dl;
};

enum { PAKIET_ZLY = -1,  /* malformed, a fragment, too short: dropped */
       PAKIET_UDP = 1,   /* *u filled */
       PAKIET_INNY = 2 }; /* a whole IPv4 packet of another protocol (TCP…): answered with pakiet_icmp_odmowa */

int pakiet_rozbierz(const uint8_t *p, size_t n, struct pakiet_udp *u);
/* The IPv4 packet of a UDP datagram (with both checksums) into b: its length, 0 when it does not fit. */
size_t pakiet_udp_zbuduj(uint8_t *b, size_t maks, const struct pakiet_udp *u);
/* ICMP "destination unreachable — communication administratively prohibited" (type 3, code 13) about the IPv4 packet
 * p[0..n) (at least its header and 8 bytes; pakiet_rozbierz said UDP or INNY), from its destination to its source: its
 * length, 0 when p is not such a packet or b is too small. */
size_t pakiet_icmp_odmowa(uint8_t *b, size_t maks, const uint8_t *p, size_t n);
/* The same about a UDP datagram of the zone known only by its flow (ODMOWA from K1: the datagram itself is gone). */
size_t pakiet_icmp_odmowa_udp(uint8_t *b, size_t maks, uint32_t cel, uint16_t port_celu, uint16_t port_zrodla);

#endif
