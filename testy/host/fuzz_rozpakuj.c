/* libFuzzer harness for the reader of an application's package (src/strefa/gosc/rozpakuj.c, gzip.c; 0.14.0 step 3,
 * ADR 0070 T7): the package comes from its maker's site — arbitrary bytes. The input's first byte chooses: odd — the
 * rest is a gzip stream (then its tar, if it unpacks), even — the rest is the tar itself, cut to whole blocks. Whatever
 * the bytes: no read outside them, every entry given to the callback has a name the rules allow and data inside the tar,
 * and a package is either read whole or not at all (the callback counts match the first pass). */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "rozpakuj.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

struct granice {
    const uint8_t *od, *do_;
    int ile;
};

static int sprawdz(void *u, const struct rozp_wpis *w)
{
    struct granice *g = u;
    if ((w->nazwa[0] != '\0' && !rozpakuj_nazwa_dobra(w->nazwa)) || (w->katalog && (w->dane != NULL || w->dl != 0)) ||
        (!w->katalog && w->dl > 0 && (w->dane < g->od || w->dane + w->dl > g->do_)))
        abort();
    g->ile++;
    return 0;
}

static void tar(const uint8_t *t, size_t n)
{
    struct granice g = { t, t + n, 0 };
    int r = rozpakuj_tar(t, n - n % 512, "Discord", sprawdz, &g);
    if (r != ROZP_OK && g.ile != 0) /* a bad package: nothing given */
        abort();
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    uint8_t *w;
    size_t dl;
    if (size < 1)
        return 0;
    if ((data[0] & 1) == 0) {
        tar(data + 1, size - 1);
        return 0;
    }
    if (rozpakuj_gzip(data + 1, size - 1, 1u << 20, &w, &dl) == ROZP_OK) {
        tar(w, dl);
        free(w);
    }
    return 0;
}
