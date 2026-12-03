/* Fuzzing of the partition table reader (0.14.5 step 1, ADR 0072): the input is a disk — its first byte picks the sector
 * size (512 / 4096), the rest is the disk's beginning; its end (where the second copy lives) is the same bytes again,
 * so both copies can be reached. Whatever the input, the reader must not crash, and the map it makes must pass nadzorca's
 * check (k1_mapa_sprawdz) — a map the writing program makes is never one nadzorca refuses. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "gpt_czytaj.h"
#include "k1_mapa.h"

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
    return 0;
}
