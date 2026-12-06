/* K1 dekoder muzyki — a whole file → its samples, 48 kHz float stereo, in parts (0.17.5, ADR 0084): the decoder of the
 * format (biblioteki.c) block after block, each through przelicz.c into the part being filled; a full part (the first:
 * K1_MUZ_CZESC_PIERWSZA, so the track starts at once; then K1_MUZ_CZESC_RAMEK) goes out as a sealed memfd. Never more
 * than K1_MUZ_MAKS_RAMEK frames in all. */
#include <math.h>
#include <stdlib.h>
#include <unistd.h>

#include "dekoder_muzyki.h"
#include "k1_memfd.h"

#define BLOK 4096 /* frames asked of the decoder at once */

struct graj {
    float *czesc, *blok;
    size_t w_czesci, cel;
    uint32_t nr;
    uint64_t razem;
    int (*wyslij)(int fd, uint32_t ramki, uint32_t nr, int ostatnia);
};

/* The full scale is the card's limit: what a file (an MP3's overs) or the filter's ripple puts above it is held at it
 * here, once, as the card would (and the sound service would count it as wrong); a number that is not one (never from
 * these decoders, but the file is hostile) is silence. */
static void w_skali(float *p, size_t n)
{
    for (size_t i = 0; i < n; i++)
        p[i] = !isfinite(p[i]) ? 0.0f : p[i] > 1.0f ? 1.0f : p[i] < -1.0f ? -1.0f : p[i];
}

/* The part filled so far out (`ostatnia`): 0, or K1_MUZ_BLAD_* */
static int wyslij_czesc(struct graj *g, int ostatnia)
{
    int fd, r;
    w_skali(g->czesc, g->w_czesci * 2);
    fd = k1_memfd_z_danymi("k1-muzyka", g->czesc, g->w_czesci * K1_MUZ_RAMKA);
    if (fd < 0)
        return K1_MUZ_BLAD_PAMIEC;
    r = g->wyslij(fd, (uint32_t)g->w_czesci, g->nr++, ostatnia);
    close(fd);
    g->w_czesci = 0;
    g->cel = K1_MUZ_CZESC_RAMEK;
    return r == 0 ? 0 : K1_MUZ_BLAD_USZKODZONY;
}

static int petla(struct graj *g, struct muz_zrodlo *z, struct muz_przelicz *p)
{
    size_t ile;
    int r;
    while ((ile = muz_zrodlo_czytaj(z, g->blok, BLOK)) > 0) {
        if ((g->w_czesci >= g->cel || g->w_czesci + muz_przelicz_maks(p, ile) > K1_MUZ_CZESC_RAMEK) &&
            (r = wyslij_czesc(g, 0)) != 0)
            return r;
        g->w_czesci += muz_przelicz(p, g->blok, ile, g->czesc + g->w_czesci * 2, K1_MUZ_CZESC_RAMEK - g->w_czesci);
        g->razem += ile;
        if ((uint64_t)g->nr * K1_MUZ_CZESC_RAMEK + g->w_czesci > K1_MUZ_MAKS_RAMEK)
            return K1_MUZ_BLAD_DLUGI;
    }
    if (g->w_czesci + muz_przelicz_maks(p, 0) > K1_MUZ_CZESC_RAMEK && (r = wyslij_czesc(g, 0)) != 0)
        return r;
    g->w_czesci += muz_przelicz(p, NULL, 0, g->czesc + g->w_czesci * 2, K1_MUZ_CZESC_RAMEK - g->w_czesci);
    if (g->razem == 0 || g->w_czesci == 0)
        return K1_MUZ_BLAD_USZKODZONY; /* not one sample in it */
    return wyslij_czesc(g, 1);
}

int muz_graj(const uint8_t *dane, size_t n, int typ, int (*wyslij)(int fd, uint32_t ramki, uint32_t nr, int ostatnia))
{
    struct muz_zrodlo z;
    struct muz_przelicz *p;
    struct graj g = { NULL, NULL, 0, K1_MUZ_CZESC_PIERWSZA, 0, 0, wyslij };
    int r = muz_zrodlo_otworz(&z, typ, dane, n);
    if (r != 0)
        return r;
    if (z.ramki != 0 && z.ramki / z.czestotliwosc > K1_MUZ_MAKS_S) {
        muz_zrodlo_zamknij(&z);
        return K1_MUZ_BLAD_DLUGI; /* its header says so: no need to decode it first */
    }
    p = muz_przelicz_nowe(z.czestotliwosc);
    g.czesc = malloc((size_t)K1_MUZ_CZESC_RAMEK * K1_MUZ_RAMKA);
    g.blok = malloc(BLOK * 2 * sizeof *g.blok);
    r = p == NULL || g.czesc == NULL || g.blok == NULL ? K1_MUZ_BLAD_PAMIEC : petla(&g, &z, p);
    free(g.czesc);
    free(g.blok);
    muz_przelicz_koniec(p);
    muz_zrodlo_zamknij(&z);
    return r;
}
