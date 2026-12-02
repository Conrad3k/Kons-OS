/* K1 — the frames of a zone's UDP port (0.14.0 step 4, ADR 0071): vsock port K1_UDP_PORT between the relay in the zone
 * (src/strefa/przekaznik/udp.c: the datagrams of the zone's card k1udp) and the zone's VMM (src/strefa/udp.c). One
 * connection, a stream of frames both ways; each a header of 12 bytes (little-endian) and its datagram:
 *   type u16, length of the datagram u16, the far address u32 (IPv4, as a number), the far port u16, the zone's port u16
 *   DANE    (both ways) 1..K1_UDP_DANE_MAKS bytes of one datagram: from the zone — to the far address and port, from
 *           the zone's port; from K1 — from the far address and port, to the zone's port
 *   ODMOWA  (only from K1) no datagram: K1 gives this flow no socket (the zone's row, D3, the limit) — the relay tells
 *           the program in the zone at once (ICMP "communication administratively prohibited")
 * A flow is (the zone's port, the far address, the far port). The far address is a host on the internet as for TCP
 * (k1_siec_serwer_dobry; nadzorca also checks D3), ports 1..65535. Everything from the zone is hostile: k1_udp_czytaj
 * checks every field; a frame against the rules ends the connection. Pure functions: host test test_udp_strefy.c,
 * fuzzing fuzz_udp_strefy.c. */
#ifndef K1_UDP_STREFY_H
#define K1_UDP_STREFY_H

#include <stddef.h>
#include <stdint.h>

#define K1_UDP_PORT 4                /* the VMM's port (1: control, 2: connections, 3: files) */
#define K1_UDP_BUFOR 65536u          /* each way: the credit the VMM announces */
#define K1_UDP_NAGLOWEK 12
#define K1_UDP_MTU 1500              /* the zone's card k1udp: an IPv4 datagram without fragments */
#define K1_UDP_DANE_MAKS (K1_UDP_MTU - 28) /* bytes of one datagram: the card's MTU less the IPv4 and UDP headers */
#define K1_UDP_RAMKA_MAKS (K1_UDP_NAGLOWEK + K1_UDP_DANE_MAKS)

enum { K1_UDP_DANE = 1, K1_UDP_ODMOWA = 2 };

struct k1_udp_ramka {
    uint16_t typ;
    uint32_t adres;            /* the far host (IPv4 as a number: 10.0.2.2 = 0x0A000202) */
    uint16_t port;             /* its port */
    uint16_t nasz;             /* the zone's port */
    const uint8_t *dane;       /* DANE: in the reader's buffer */
    uint16_t dl;               /* DANE: 1..K1_UDP_DANE_MAKS; ODMOWA: 0 */
};

/* The frame r into b (at most maks bytes): its length, 0 when it does not fit or r breaks the rules. */
size_t k1_udp_zapisz(const struct k1_udp_ramka *r, uint8_t *b, size_t maks);
/* The first frame of b[0..n): its whole length (> 0; r->dane points into b), 0 more bytes needed, -1 against the rules
 * (an unknown type, ODMOWA from the zone, a length out of range, ODMOWA with a datagram, a bad address, port 0).
 * od_strefy: 1 for frames from the zone (the VMM), 0 from K1 (the relay). */
int k1_udp_czytaj(const uint8_t *b, size_t n, int od_strefy, struct k1_udp_ramka *r);

#endif
