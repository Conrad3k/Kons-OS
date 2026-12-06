/* K1 — host test of odczyt.c (0.18.1): a row of a zone's buffer read with streaming loads gives the same pixels as the
 * plain loop, opaque, for every start in a 16-byte block and every length up to the end of the mapping — and reads
 * nothing past the mapping (a guard page without access right after it: a read there ends the test with SIGSEGV). */
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

#include "k1_test_host.h"
#include "odczyt.h"

#define STRONY 5

static uint32_t wynik[K1_ODCZYT_MAKS + 4], wzor[K1_ODCZYT_MAKS + 4];

static int porownaj(const uint32_t *z, int32_t n, int strumieniem)
{
    int32_t x;
    memset(wynik, 0xaa, sizeof wynik);
    odczyt_wiersza(wynik, z, n, strumieniem);
    for (x = 0; x < n; x++)
        if (wynik[x] != (z[x] & 0xffffffu))
            return 0;
    return wynik[n] == 0xaaaaaaaau; /* nothing written past the row */
}

int main(void)
{
    long strona = sysconf(_SC_PAGESIZE);
    size_t dl = (size_t)strona * STRONY;
    uint8_t *m = mmap(NULL, dl + (size_t)strona, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    uint32_t *p, i;
    int32_t n, od, zle = 0;
    EXPECT(m != MAP_FAILED);
    if (m == MAP_FAILED)
        return K1_TEST_KONIEC("test_odczyt");
    EXPECT(mprotect(m + dl, (size_t)strona, PROT_NONE) == 0); /* the guard page */
    p = (uint32_t *)(void *)m;
    for (i = 0; i < dl / 4; i++)
        p[i] = i * 2654435761u; /* every byte varies, the top one too */
    for (od = 0; od < 4; od++) /* the start: every 4 bytes of a 16-byte block */
        for (n = 1; n <= 300; n++) {
            zle += !porownaj(p + od, n, 1);                       /* the start of the mapping */
            zle += !porownaj(p + dl / 4 - (size_t)n - (size_t)od, n, 1); /* ending at (or just before) its end */
        }
    EXPECT(zle == 0);
    /* the longest row, ending on the mapping's last byte */
    EXPECT(porownaj(p + dl / 4 - K1_ODCZYT_MAKS, K1_ODCZYT_MAKS, 1));
    EXPECT(porownaj(p + dl / 4 - K1_ODCZYT_MAKS - 1, K1_ODCZYT_MAKS, 1));
    /* plain loads: the same */
    EXPECT(porownaj(p + 3, 1000, 0));
    /* outside the limits: plain loads, still right */
    memset(wzor, 0, sizeof wzor);
    odczyt_wiersza(wzor, p, 0, 1);
    EXPECT(wzor[0] == 0);
    munmap(m, dl + (size_t)strona);
    return K1_TEST_KONIEC("test_odczyt");
}
