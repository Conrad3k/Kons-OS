/* Fuzzing of the partition table reader (0.14.8 step 1, ADR 0072): the input is a disk — its first byte picks the sector
 * size (512 / 4096), the rest is the disk's beginning; its end (where the second copy lives) is the same bytes again,
 * so both copies can be reached. Whatever the input, the reader must not crash, and the map it makes must pass nadzorca's
 * check (k1_mapa_sprawdz) — a map the writing program makes is never one nadzorca refuses.
 * 0.14.8 step 2 (ADR 0076): the same disk read as a table K1 may change (gpt_obok.c) — K1's entries away, K1 into the
 * largest free space of the map: the headers after the change pass their own check; and the write window of that free
 * space (k1_okno_zapisu.c) lets no byte of a partition of the map through. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gpt_czytaj.h"
#include "gpt_obok.h"
#include "k1_mapa.h"
#include "k1_okno_zapisu.h"

struct obraz {
    const uint8_t *b;
    size_t n;
    uint64_t dysk; /* bytes of the disk: the input at its start and again at its end */
};

static int czytaj(void *ctx, uint64_t bajt, void *buf, uint32_t n)
{
    const struct obraz *o = ctx;
    uint8_t *out = buf;
    uint32_t i;
    if (bajt > o->dysk || n > o->dysk - bajt)
        return -1;
    for (i = 0; i < n; i++) {
        uint64_t p = bajt + i, k = o->dysk - p; /* k: bytes to the end */
        out[i] = p < o->n ? o->b[p] : k <= o->n ? o->b[o->n - k] : 0;
    }
    return 0;
}

/* The window of the largest free space never covers a partition of the map. */
static void okno(const struct k1_mapa_dysk *d, int w)
{
    struct k1_okno o;
    int i;
    if (k1_okno_zbuduj(d, w, w, &o) != 0)
        abort();
    for (i = 0; i < d->n; i++)
        if (d->c[i].rodzaj != K1_CZ_WOLNE && (k1_okno_pozwala(&o, d->c[i].od * d->sektor, 1) ||
                                               k1_okno_pozwala(&o, (d->c[i].od + d->c[i].dl) * d->sektor - 1, 1)))
            abort();
}

static void obok(const struct k1_gpt_we *we, const struct k1_mapa_dysk *d)
{
    static struct k1_gpt_tablica t;
    static const uint8_t losowe[32] = { 1 };
    struct k1_gpt_uklad u;
    struct k1_gpt_nagl h;
    uint32_t usun[2] = { 0, 0 };
    int w = k1_okno_najwieksze_wolne(d);
    if (w >= 0)
        okno(d, w);
    if (k1_gpt_tablica_czytaj(we, d->sektor, d->sektory, &t) != 0)
        return;
    if (k1_gpt_wpisy_k1(&t, usun) != 0)
        usun[0] = usun[1] = 0;
    memset(&u, 0, sizeof u);
    u.sektor = d->sektor;
    u.sektory = d->sektory;
    if (w >= 0 && d->c[w].dl >= 2) { /* small: the fuzzer's disks are small — the size rule is k1_gpt_obok_uklad's */
        u.efi_od = d->c[w].od;
        u.efi_do = u.efi_od + d->c[w].dl / 2 - 1;
        u.dane_od = u.efi_do + 1;
        u.dane_do = d->c[w].od + d->c[w].dl - 1;
    }
    if (k1_gpt_zmien(&t, usun, w >= 0 && d->c[w].dl >= 2 ? &u : NULL, losowe) == 0 &&
        (k1_gpt_nagl_sprawdz(t.glowny, d->sektor, d->sektory, 1, &h) != 1 ||
         k1_gpt_nagl_sprawdz(t.zapasowy, d->sektor, d->sektory, t.g.drugi, &h) != 1 || h.crc_wpisow != k1_crc32(t.wpisy, t.wpisy_dl)))
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *dane, size_t n);
int LLVMFuzzerTestOneInput(const uint8_t *dane, size_t n)
{
    static struct k1_mapa pyt, m, w;
    struct obraz o;
    struct k1_gpt_we we = { czytaj, &o };
    struct k1_mapa_dysk *d;
    if (n < 2)
        return 0;
    o.b = dane + 1;
    o.n = n - 1;
    memset(&m, 0, sizeof m);
    d = &m.d[0];
    d->sektor = dane[0] & 1 ? 4096 : 512;
    d->sektory = (dane[0] & 2 ? 64 : 4) * 1024 * 1024 / d->sektor * (dane[0] & 4 ? 1 : 3);
    o.dysk = d->sektory * d->sektor;
    k1_mapa_pytanie(&pyt, 1, &d->sektor, &d->sektory);
    m.magia = pyt.magia, m.wersja = pyt.wersja, m.n = 1;
    if (k1_gpt_czytaj(&we, d) == 0 && k1_mapa_sprawdz(&m, sizeof m, &pyt, &w) != 0)
        abort();
    obok(&we, d);
    return 0;
}
