/* K1 strefa — the hash tree of an application's image from the Sklep (drzewo.h). Pure. */
#include <string.h>

#include "drzewo.h"
#include "k1_sha256.h"
#include "k1_verity.h"

#define NA_BLOK_BITY 7u /* 128 hashes of 32 bytes in a hash block */

static int hex(const char *s, uint8_t *out, size_t n)
{
    for (size_t i = 0; i < 2 * n; i++) {
        char c = s[i];
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
        if (v < 0)
            return -1;
        out[i / 2] = (uint8_t)(i % 2 ? (out[i / 2] << 4) | v : v);
    }
    return s[2 * n] == '\0' ? 0 : -1;
}

static void skrot_bloku(const struct drzewo *d, const uint8_t *blok, uint8_t out[32])
{
    struct k1_sha256 c;
    k1_sha256_init(&c);
    k1_sha256_dodaj(&c, d->sol, d->sol_dl);
    k1_sha256_dodaj(&c, blok, DRZEWO_BLOK);
    k1_sha256_koniec(&c, out);
}

/* Constant time is not needed (nothing here is secret); a plain comparison of the 32 bytes. */
static int rowne(const uint8_t *a, const uint8_t *b)
{
    return memcmp(a, b, 32) == 0;
}

int drzewo_start(struct drzewo *d, const char *skrot, uint64_t bloki)
{
    uint64_t pozycja = 0;
    memset(d, 0, sizeof *d);
    if (skrot == NULL || bloki == 0 || bloki > (1ull << 40) || hex(skrot, d->korzen, 32) != 0 ||
        sizeof K1_VERITY_SOL - 1 > 2 * sizeof d->sol || hex(K1_VERITY_SOL, d->sol, (sizeof K1_VERITY_SOL - 1) / 2) != 0)
        return -1;
    d->sol_dl = (sizeof K1_VERITY_SOL - 1) / 2;
    d->bloki = bloki;
    while ((bloki - 1) >> (NA_BLOK_BITY * (unsigned)d->poziomy)) /* as the kernel: levels until one block holds all */
        d->poziomy++;
    if (d->poziomy > DRZEWO_POZIOMY_MAKS)
        return -1;
    for (int i = d->poziomy - 1; i >= 0; i--) { /* the top level first */
        unsigned b = NA_BLOK_BITY * (unsigned)(i + 1);
        d->poczatek[i] = pozycja;
        pozycja += (bloki + (1ull << b) - 1) >> b;
    }
    d->bloki_drzewa = pozycja;
    return 0;
}

/* The hash of block `nr` at level `poziom` (level 0: data blocks) in the tree's level above it. */
static const uint8_t *skrot_w_drzewie(const struct drzewo *d, uint64_t nr, int poziom)
{
    uint64_t blok = d->poczatek[poziom] + (nr >> NA_BLOK_BITY);
    return d->wezly + blok * DRZEWO_BLOK + (nr & ((1u << NA_BLOK_BITY) - 1)) * 32;
}

int drzewo_sprawdz(struct drzewo *d, const uint8_t *wezly)
{
    uint8_t s[32];
    d->wezly = NULL;
    if (wezly == NULL || d->bloki == 0)
        return -1;
    if (d->poziomy == 0) { /* one data block: nothing to check here, its hash is the root hash */
        d->wezly = wezly;
        return 0;
    }
    skrot_bloku(d, wezly + d->poczatek[d->poziomy - 1] * DRZEWO_BLOK, s);
    if (!rowne(s, d->korzen))
        return -1;
    d->wezly = wezly; /* for skrot_w_drzewie: each level is checked by the one above it, top down */
    for (int i = d->poziomy - 2; i >= 0; i--) {
        unsigned bity = NA_BLOK_BITY * (unsigned)(i + 1);
        uint64_t n = (d->bloki + (1ull << bity) - 1) >> bity; /* the blocks of level i */
        for (uint64_t b = 0; b < n; b++) {
            skrot_bloku(d, wezly + (d->poczatek[i] + b) * DRZEWO_BLOK, s);
            if (!rowne(s, skrot_w_drzewie(d, b, i + 1))) {
                d->wezly = NULL;
                return -1;
            }
        }
    }
    return 0;
}

int drzewo_blok(const struct drzewo *d, uint64_t nr, const uint8_t *blok)
{
    uint8_t s[32];
    if (d->wezly == NULL || nr >= d->bloki)
        return -1;
    skrot_bloku(d, blok, s);
    return rowne(s, d->poziomy == 0 ? d->korzen : skrot_w_drzewie(d, nr, 0)) ? 0 : -1;
}
