/* K1 gosc — the gzip part of the reader of an application's package (rozpakuj.h): Wuffs' gzip decoder (ADR 0032 —
 * the same generated C K1's picture decoder uses, src/zewnetrzne/wuffs/, unchanged; here only the modules gzip needs).
 * Pure: one gzip member, its CRC-32 and length checked by Wuffs, nothing after it, at most `maks` bytes out. */
#define WUFFS_IMPLEMENTATION
#define WUFFS_CONFIG__STATIC_FUNCTIONS
#define WUFFS_CONFIG__MODULES
#define WUFFS_CONFIG__MODULE__BASE
#define WUFFS_CONFIG__MODULE__CRC32
#define WUFFS_CONFIG__MODULE__DEFLATE
#define WUFFS_CONFIG__MODULE__GZIP
#include "wuffs-v0.4.c"

#include <stdlib.h>

#include "rozpakuj.h"

int rozpakuj_gzip(const uint8_t *gz, size_t n, size_t maks, uint8_t **wynik, size_t *dl)
{
    wuffs_gzip__decoder *d;
    wuffs_base__io_buffer zr, cel;
    wuffs_base__status st;
    uint8_t praca[WUFFS_GZIP__DECODER_WORKBUF_LEN_MAX_INCL_WORST_CASE];
    uint8_t *b;
    int r = ROZP_GZIP;
    *wynik = NULL;
    *dl = 0;
    if (gz == NULL || n == 0 || n > ROZP_GZ_MAKS || maks == 0)
        return n > ROZP_GZ_MAKS ? ROZP_ZA_DUZA : ROZP_GZIP;
    if (n >= 18) { /* the length the member says it has (its last 4 bytes; Wuffs checks it): no more memory than that */
        size_t isize = (size_t)gz[n - 4] | (size_t)gz[n - 3] << 8 | (size_t)gz[n - 2] << 16 | (size_t)gz[n - 1] << 24;
        if (isize > maks)
            return ROZP_ZA_DUZA;
        maks = isize > 0 ? isize : 1;
    }
    d = wuffs_gzip__decoder__alloc();
    b = malloc(maks);
    if (d == NULL || b == NULL) {
        free(d);
        free(b);
        return ROZP_ZA_DUZA;
    }
    zr = wuffs_base__ptr_u8__reader((uint8_t *)(uintptr_t)gz, n, true);
    cel = wuffs_base__ptr_u8__writer(b, maks);
    st = wuffs_gzip__decoder__transform_io(d, &cel, &zr, wuffs_base__make_slice_u8(praca, sizeof praca));
    if (st.repr == NULL && zr.meta.ri == n) /* the whole stream, and nothing after it (a second member: rejected) */
        r = ROZP_OK;
    else if (st.repr == wuffs_base__suspension__short_write)
        r = ROZP_ZA_DUZA;
    free(d);
    if (r != ROZP_OK) {
        free(b);
        return r;
    }
    *wynik = b;
    *dl = cel.meta.wi;
    return ROZP_OK;
}
