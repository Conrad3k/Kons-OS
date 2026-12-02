/* K1 — host test of the packets of the zone's card k1udp (src/strefa/przekaznik/pakiety.c; 0.14.0 step 4, ADR 0071):
 * a UDP datagram built and read back (both checksums right — counted here independently, as RFC 1071 says), the
 * largest; a TCP packet → INNY and its ICMP error (type 3, code 13, the quoted header and 8 bytes, addresses swapped,
 * checksums right); the ICMP error about a flow K1 refused; NEGATIVE: fragments (MF, offset), IPv6, a header shorter
 * than 20, a total length over the bytes, a UDP length over the packet or under 9, port 0, multicast and broadcast
 * destinations, an ICMP packet (never an error about an error), too short, no room for the answer. */
#include <string.h>

#include "k1_test_host.h"
#include "pakiety.h"

/* The Internet checksum over b[0..n) (with the checksum inside: 0 when right). */
static unsigned sprawdz(const uint8_t *b, size_t n, unsigned s)
{
    for (size_t i = 0; i < n; i++)
        s += i & 1 ? b[i] : (unsigned)b[i] << 8;
    while (s >> 16)
        s = (s & 0xffff) + (s >> 16);
    return (~s) & 0xffff;
}

/* The UDP checksum is right: the pseudo header with the datagram. */
static int udp_dobry(const uint8_t *p)
{
    unsigned dl = (unsigned)(p[24] << 8 | p[25]), s = 17 + dl;
    for (int i = 12; i < 20; i += 2)
        s += (unsigned)(p[i] << 8 | p[i + 1]);
    return sprawdz(p + 20, dl, s) == 0;
}

static int rodzaj(const uint8_t *p, size_t n)
{
    struct pakiet_udp u;
    return pakiet_rozbierz(p, n, &u);
}

int main(void)
{
    static uint8_t dane[1472], b[1600], c[1600], icmp[PAKIET_ICMP_MAKS];
    struct pakiet_udp u = { 0x0A000202u, PAKIET_ADRES_GOSCIA, 8791, 40000, dane, 100 }, o;
    size_t n, m;
    for (size_t i = 0; i < sizeof dane; i++)
        dane[i] = (uint8_t)(i * 13 + 1);
    n = pakiet_udp_zbuduj(b, sizeof b, &u);
    EXPECT(n == 128 && b[0] == 0x45 && b[9] == 17 && b[2] == 0 && b[3] == 128 && sprawdz(b, 20, 0) == 0 && udp_dobry(b));
    u = (struct pakiet_udp){ PAKIET_ADRES_GOSCIA, 0x5DB8D822u, 40000, 50000, dane, 100 };
    n = pakiet_udp_zbuduj(b, sizeof b, &u);
    EXPECT(pakiet_rozbierz(b, n, &o) == PAKIET_UDP && o.zrodlo == PAKIET_ADRES_GOSCIA && o.cel == 0x5DB8D822u &&
           o.port_zrodla == 40000 && o.port_celu == 50000 && o.dl == 100 && memcmp(o.dane, dane, 100) == 0);
    EXPECT(pakiet_rozbierz(b, n + 20, &o) == PAKIET_UDP && o.dl == 100); /* bytes after the packet: not its own */
    u.dl = 1472;
    n = pakiet_udp_zbuduj(b, sizeof b, &u);
    EXPECT(n == 1500 && udp_dobry(b) && pakiet_rozbierz(b, n, &o) == PAKIET_UDP && o.dl == 1472);
    EXPECT(pakiet_udp_zbuduj(b, 1499, &u) == 0); /* no room */
    /* the ICMP error about this datagram */
    m = pakiet_icmp_odmowa(icmp, sizeof icmp, b, n);
    EXPECT(m == 56 && icmp[9] == 1 && icmp[20] == 3 && icmp[21] == 13 && sprawdz(icmp, 20, 0) == 0 &&
           sprawdz(icmp + 20, 36, 0) == 0 && memcmp(icmp + 12, b + 16, 4) == 0 && memcmp(icmp + 16, b + 12, 4) == 0 &&
           memcmp(icmp + 28, b, 28) == 0);
    EXPECT(pakiet_rozbierz(icmp, m, &o) == PAKIET_ZLY); /* never an error about an error */
    EXPECT(pakiet_icmp_odmowa(c, sizeof c, icmp, m) == 0);
    EXPECT(pakiet_icmp_odmowa(c, 55, b, n) == 0);
    /* the error about a refused flow: the same as about its datagram, without the datagram */
    m = pakiet_icmp_odmowa_udp(c, sizeof c, 0x5DB8D822u, 50000, 40000);
    EXPECT(m == 56 && memcmp(c, icmp, 22) == 0 && c[48] == 0x9c && c[49] == 0x40 && c[50] == 0xc3 && c[51] == 0x50);
    /* a TCP packet (SYN to 93.184.216.34:443): INNY, its error */
    memcpy(c, b, 40);
    c[9] = 6, c[2] = 0, c[3] = 40;
    EXPECT(rodzaj(c, 40) == PAKIET_INNY && pakiet_icmp_odmowa(icmp, sizeof icmp, c, 40) == 56);
    /* with IP options (a header of 24 bytes): the whole header quoted */
    memset(c, 0, sizeof c);
    memcpy(c, b, 20);
    c[0] = 0x46, c[2] = 0, c[3] = 32;
    memcpy(c + 24, b + 20, 8);
    c[28] = 0, c[29] = 8; /* UDP length 8: an empty datagram */
    EXPECT(rodzaj(c, 32) == PAKIET_ZLY && pakiet_icmp_odmowa(icmp, sizeof icmp, c, 32) == 60);
    c[29] = 9, c[3] = 33;
    EXPECT(rodzaj(c, 33) == PAKIET_UDP);
    /* NEGATIVE: everything else */
    memcpy(c, b, n);
    c[6] = 0x20; /* MF */
    EXPECT(rodzaj(c, n) == PAKIET_ZLY && pakiet_icmp_odmowa(icmp, sizeof icmp, c, n) == 0);
    c[6] = 0x00, c[7] = 0x10; /* an offset */
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[6] = 0x40, c[7] = 0; /* DF only: fine */
    EXPECT(rodzaj(c, n) == PAKIET_UDP);
    c[0] = 0x65;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[0] = 0x44;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[0] = 0x45;
    EXPECT(rodzaj(c, n - 1) == PAKIET_ZLY && rodzaj(c, 27) == PAKIET_ZLY && rodzaj(c, 0) == PAKIET_ZLY);
    c[24] = 0x05, c[25] = 0xDD; /* UDP length 1501 */
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[24] = 0, c[25] = 8;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[24] = 0, c[25] = 7;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    memcpy(c, b, n);
    c[22] = c[23] = 0;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    memcpy(c, b, n);
    c[20] = c[21] = 0;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    memcpy(c, b, n);
    c[16] = 224, c[17] = 0, c[18] = 0, c[19] = 251; /* mDNS */
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[16] = c[17] = c[18] = c[19] = 255;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[9] = 6; /* TCP to the broadcast: nobody to answer */
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    c[16] = 127, c[17] = 0, c[18] = 0, c[19] = 1;
    EXPECT(rodzaj(c, n) == PAKIET_ZLY);
    return K1_TEST_KONIEC("pakiety");
}
