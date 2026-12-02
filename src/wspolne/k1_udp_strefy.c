/* K1 — the frames of a zone's UDP port (0.14.0 step 4, ADR 0071): k1_udp_strefy.h. Pure: no I/O, no allocation. */
#include "k1_udp_strefy.h"

#include <string.h>

#include "k1_siec.h"

static void pisz16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8);
}

static void pisz32(uint8_t *p, uint32_t v)
{
    pisz16(p, (uint16_t)v), pisz16(p + 2, (uint16_t)(v >> 16));
}

static uint16_t czytaj16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t czytaj32(const uint8_t *p)
{
    return czytaj16(p) | (uint32_t)czytaj16(p + 2) << 16;
}

/* The fields every frame must have right (both ways). */
static int dobra(uint16_t typ, uint16_t dl, uint32_t adres, uint16_t port, uint16_t nasz)
{
    if (typ == K1_UDP_DANE ? dl < 1 || dl > K1_UDP_DANE_MAKS : typ != K1_UDP_ODMOWA || dl != 0)
        return 0;
    return k1_siec_serwer_dobry(adres) && port != 0 && nasz != 0;
}

size_t k1_udp_zapisz(const struct k1_udp_ramka *r, uint8_t *b, size_t maks)
{
    size_t n = K1_UDP_NAGLOWEK + r->dl;
    if (!dobra(r->typ, r->dl, r->adres, r->port, r->nasz) || n > maks || (r->dl > 0 && r->dane == NULL))
        return 0;
    pisz16(b, r->typ);
    pisz16(b + 2, r->dl);
    pisz32(b + 4, r->adres);
    pisz16(b + 8, r->port);
    pisz16(b + 10, r->nasz);
    if (r->dl > 0)
        memcpy(b + K1_UDP_NAGLOWEK, r->dane, r->dl);
    return n;
}

int k1_udp_czytaj(const uint8_t *b, size_t n, int od_strefy, struct k1_udp_ramka *r)
{
    memset(r, 0, sizeof *r);
    if (n < K1_UDP_NAGLOWEK)
        return 0;
    r->typ = czytaj16(b);
    r->dl = czytaj16(b + 2);
    r->adres = czytaj32(b + 4);
    r->port = czytaj16(b + 8);
    r->nasz = czytaj16(b + 10);
    if (!dobra(r->typ, r->dl, r->adres, r->port, r->nasz) || (od_strefy && r->typ != K1_UDP_DANE))
        return -1;
    if (n < (size_t)K1_UDP_NAGLOWEK + r->dl)
        return 0;
    r->dane = r->dl > 0 ? b + K1_UDP_NAGLOWEK : NULL;
    return K1_UDP_NAGLOWEK + r->dl;
}
