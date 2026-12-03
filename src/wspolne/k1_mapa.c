/* K1 — the map of the disks: the question, the check of the answer, the kinds of partitions. See k1_mapa.h. */
#include "k1_mapa.h"

#include <string.h>

#include "k1_bajty.h"

struct rodzaj_guid {
    uint8_t rodzaj;
    uint32_t a;
    uint16_t b, c, d;
    uint64_t e;
};

#define WIERSZ(r, nazwa, a, b, c, d, e) { r, a, b, c, d, e },
static const struct rodzaj_guid rodzaje[] = { K1_RODZAJE_CZESCI(WIERSZ) };
#undef WIERSZ

static const char *const nazwy[K1_CZ_RODZAJ_MAKS + 1] = {
    [K1_CZ_WOLNE] = "wolne miejsce",
    [K1_CZ_NIEZNANA] = "nieznana partycja",
    [K1_CZ_EFI] = "partycja startowa EFI",
    [K1_CZ_MSR] = "zastrzeżona Microsoft",
    [K1_CZ_WINDOWS] = "Windows",
    [K1_CZ_WIN_ODZYSK] = "Odzyskiwanie Windows",
    [K1_CZ_DANE] = "partycja z danymi",
    [K1_CZ_LINUX] = "Linux",
    [K1_CZ_MACOS] = "macOS",
    [K1_CZ_K1_EFI] = "Kons K1 (system)",
    [K1_CZ_K1_DANE] = "Kons K1 (Twoje dane)",
};

const char *k1_mapa_nazwa(int rodzaj)
{
    return rodzaj >= 0 && rodzaj <= K1_CZ_RODZAJ_MAKS ? nazwy[rodzaj] : "";
}

enum k1_cz_rodzaj k1_mapa_rodzaj_guid(const uint8_t g[16])
{
    size_t i;
    for (i = 0; i < sizeof rodzaje / sizeof rodzaje[0]; i++) {
        const struct rodzaj_guid *r = &rodzaje[i];
        int k;
        if (k1_c32(g) != r->a || k1_c16(g + 4) != r->b || k1_c16(g + 6) != r->c || g[8] != (uint8_t)(r->d >> 8) ||
            g[9] != (uint8_t)r->d)
            continue;
        for (k = 0; k < 6 && g[10 + k] == (uint8_t)(r->e >> (8 * (5 - k))); k++)
            ;
        if (k == 6)
            return (enum k1_cz_rodzaj)r->rodzaj;
    }
    return K1_CZ_NIEZNANA;
}

uint64_t k1_mapa_mib(uint64_t sektory, uint32_t sektor)
{
    return sektor == 0 ? 0 : sektory / (K1_MAPA_MIB / sektor);
}

void k1_mapa_pytanie(struct k1_mapa *m, int n, const uint32_t *sektor, const uint64_t *sektory)
{
    int i;
    memset(m, 0, sizeof *m);
    m->magia = K1_MAPA_MAGIA;
    m->wersja = K1_MAPA_WERSJA;
    m->n = (uint8_t)(n < 0 ? 0 : n > (int)K1_MAPA_DYSKI ? (int)K1_MAPA_DYSKI : n);
    for (i = 0; i < m->n; i++) {
        m->d[i].sektor = sektor[i];
        m->d[i].sektory = sektory[i];
    }
}

static int zera(const uint8_t *p, size_t n)
{
    while (n-- > 0)
        if (p[n] != 0)
            return 0;
    return 1;
}

static int czesc_dobra(const struct k1_mapa_czesc *c, const struct k1_mapa_dysk *d, uint64_t *pos, uint8_t *uzyte)
{
    uint64_t mib = K1_MAPA_MIB / d->sektor;
    if (!zera(c->zero, sizeof c->zero) || c->rodzaj > K1_CZ_RODZAJ_MAKS || (c->flagi & ~K1_CZ_FL_MAKS) != 0 || c->dl == 0 ||
        c->od < *pos || c->od >= d->sektory || c->dl > d->sektory - c->od)
        return 0;
    if (c->rodzaj == K1_CZ_WOLNE) {
        if (c->nr != 0 || c->flagi != 0 || c->od % mib != 0 || c->dl % mib != 0)
            return 0;
    } else {
        if (c->nr < 1 || (uzyte[(c->nr - 1) / 8] >> ((c->nr - 1) % 8) & 1) != 0)
            return 0;
        uzyte[(c->nr - 1) / 8] |= (uint8_t)(1u << ((c->nr - 1) % 8));
        if ((c->flagi & K1_CZ_FL_BITLOCKER) != 0 && c->rodzaj != K1_CZ_WINDOWS)
            return 0;
    }
    *pos = c->od + c->dl;
    return 1;
}

static int dysk_dobry(const struct k1_mapa_dysk *d, const struct k1_mapa_dysk *p)
{
    uint8_t uzyte[32] = { 0 };
    uint64_t pos = 1; /* nothing over the protective MBR */
    int i;
    if (d->sektor != p->sektor || d->sektory != p->sektory || d->zero != 0 || d->stan > K1_MAPA_STAN_MAKS ||
        (d->flagi & ~K1_MAPA_FL_MAKS) != 0 || d->n > K1_MAPA_CZESCI)
        return 0;
    if (d->stan != K1_MAPA_GPT && (d->n != 0 || d->flagi != 0))
        return 0;
    for (i = 0; i < d->n; i++)
        if (!czesc_dobra(&d->c[i], d, &pos, uzyte))
            return 0;
    for (; i < (int)K1_MAPA_CZESCI; i++) /* unused segments all zero */
        if (!zera((const uint8_t *)&d->c[i], sizeof d->c[i]))
            return 0;
    return 1;
}

int k1_mapa_sprawdz(const void *b, size_t dl, const struct k1_mapa *pyt, struct k1_mapa *m)
{
    int i;
    if (dl != sizeof *m)
        return -1;
    memcpy(m, b, sizeof *m);
    if (m->magia != K1_MAPA_MAGIA || m->wersja != K1_MAPA_WERSJA || m->n != pyt->n || m->zero != 0)
        goto zle;
    for (i = 0; i < (int)K1_MAPA_DYSKI; i++) {
        if (i >= m->n ? !zera((const uint8_t *)&m->d[i], sizeof m->d[i]) : !dysk_dobry(&m->d[i], &pyt->d[i]))
            goto zle;
    }
    return 0;
zle:
    memset(m, 0, sizeof *m);
    return -1;
}
