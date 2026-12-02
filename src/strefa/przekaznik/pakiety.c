/* K1 przekaznik — the packets of the zone's card k1udp (0.14.0 step 4, ADR 0071): pakiety.h. Pure: no I/O. */
#include "pakiety.h"

#include <string.h>

#include "k1_siec.h"

#define IP_UDP 17
#define IP_ICMP 1

static uint16_t be16(const uint8_t *p)
{
    return (uint16_t)(p[0] << 8 | p[1]);
}

static uint32_t be32(const uint8_t *p)
{
    return (uint32_t)be16(p) << 16 | be16(p + 2);
}

static void pisz16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8), p[1] = (uint8_t)v;
}

static void pisz32(uint8_t *p, uint32_t v)
{
    pisz16(p, (uint16_t)(v >> 16)), pisz16(p + 2, (uint16_t)v);
}

/* The Internet checksum's sum (RFC 1071) of b[0..n), added to s. */
static uint32_t suma(uint32_t s, const uint8_t *b, size_t n)
{
    size_t i;
    for (i = 0; i + 1 < n; i += 2)
        s += be16(b + i);
    if (i < n)
        s += (uint32_t)b[i] << 8;
    return s;
}

static uint16_t zwin(uint32_t s)
{
    while (s >> 16)
        s = (s & 0xffffu) + (s >> 16);
    return (uint16_t)~s;
}

/* A plain IPv4 header (20 bytes, no options, no fragments, TTL 64) with its checksum. */
static void naglowek_ip(uint8_t *b, uint16_t dl, uint8_t protokol, uint32_t zrodlo, uint32_t cel)
{
    memset(b, 0, 20);
    b[0] = 0x45;
    pisz16(b + 2, dl);
    b[8] = 64;
    b[9] = protokol;
    pisz32(b + 12, zrodlo);
    pisz32(b + 16, cel);
    pisz16(b + 10, zwin(suma(0, b, 20)));
}

/* The length of the IPv4 header of p when p is a whole, unfragmented IPv4 packet with at least 8 bytes after its
 * header; 0 otherwise. */
static size_t naglowek(const uint8_t *p, size_t n)
{
    size_t ihl, calosc;
    if (n < 28 || p[0] >> 4 != 4)
        return 0;
    ihl = (size_t)(p[0] & 15) * 4;
    calosc = be16(p + 2);
    if (ihl < 20 || calosc > n || calosc < ihl + 8 || (be16(p + 6) & 0x3fffu) != 0) /* MF or an offset: a fragment */
        return 0;
    return ihl;
}

int pakiet_rozbierz(const uint8_t *p, size_t n, struct pakiet_udp *u)
{
    size_t ihl = naglowek(p, n), udl;
    memset(u, 0, sizeof *u);
    if (ihl == 0 || !k1_siec_serwer_dobry(be32(p + 16)))
        return PAKIET_ZLY; /* also multicast and broadcast: nobody to answer */
    if (p[9] != IP_UDP)
        return p[9] == IP_ICMP ? PAKIET_ZLY : PAKIET_INNY; /* never an ICMP error about an ICMP packet */
    udl = be16(p + ihl + 4);
    if (udl <= 8 || udl > (size_t)be16(p + 2) - ihl || udl - 8 > 0xffffu)
        return PAKIET_ZLY;
    u->zrodlo = be32(p + 12);
    u->cel = be32(p + 16);
    u->port_zrodla = be16(p + ihl);
    u->port_celu = be16(p + ihl + 2);
    u->dane = p + ihl + 8;
    u->dl = (uint16_t)(udl - 8);
    return u->port_zrodla != 0 && u->port_celu != 0 ? PAKIET_UDP : PAKIET_ZLY;
}

size_t pakiet_udp_zbuduj(uint8_t *b, size_t maks, const struct pakiet_udp *u)
{
    size_t n = 28u + u->dl;
    uint32_t s;
    uint16_t c;
    if (n > maks || n > 0xffffu)
        return 0;
    naglowek_ip(b, (uint16_t)n, IP_UDP, u->zrodlo, u->cel);
    pisz16(b + 20, u->port_zrodla);
    pisz16(b + 22, u->port_celu);
    pisz16(b + 24, (uint16_t)(8u + u->dl));
    pisz16(b + 26, 0);
    if (u->dl > 0)
        memcpy(b + 28, u->dane, u->dl);
    s = suma(0, b + 12, 8) + IP_UDP + 8u + u->dl; /* the pseudo header: the addresses, the protocol, the UDP length */
    c = zwin(suma(s, b + 20, 8u + u->dl));
    pisz16(b + 26, c == 0 ? 0xffffu : c);
    return n;
}

size_t pakiet_icmp_odmowa(uint8_t *b, size_t maks, const uint8_t *p, size_t n)
{
    size_t ihl = naglowek(p, n), cytat = ihl + 8, dl = 28 + cytat;
    if (ihl == 0 || dl > maks || p[9] == IP_ICMP)
        return 0;
    naglowek_ip(b, (uint16_t)dl, IP_ICMP, be32(p + 16), be32(p + 12));
    memset(b + 20, 0, 8);
    b[20] = 3;  /* destination unreachable */
    b[21] = 13; /* communication administratively prohibited */
    memcpy(b + 28, p, cytat);
    pisz16(b + 22, zwin(suma(0, b + 20, 8 + cytat)));
    return dl;
}

size_t pakiet_icmp_odmowa_udp(uint8_t *b, size_t maks, uint32_t cel, uint16_t port_celu, uint16_t port_zrodla)
{
    uint8_t p[28];
    naglowek_ip(p, sizeof p, IP_UDP, PAKIET_ADRES_GOSCIA, cel);
    pisz16(p + 20, port_zrodla);
    pisz16(p + 22, port_celu);
    pisz16(p + 24, 8);
    pisz16(p + 26, 0);
    return pakiet_icmp_odmowa(b, maks, p, sizeof p);
}
