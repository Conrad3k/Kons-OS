/* libFuzzer harness: a music file (0.17.5, ADR 0084) — the description from its headers and tags
 * (src/dekoder_muzyki/opis.c, tagi.c), its record written and read back (k1_muzyka.c), and the first seconds decoded by
 * the decoders of src/zewnetrzne/muzyka through biblioteki.c and changed to 48 kHz (przelicz.c). The first byte chooses
 * the type; the rest is the file. Must hold: an accepted description reads back the same; the samples are as many as
 * asked at most. */
#include <stdlib.h>
#include <string.h>

#include "dekoder_muzyki.h"
#include "k1_dokument.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

static const int typy[] = { K1_TYP_MP3, K1_TYP_FLAC, K1_TYP_WAV, K1_TYP_VORBIS };

#define RAMKI 4096
#define KROKI 24 /* about 2 s at 48 kHz: what the first part of GRAJ is */

static void dekoduj(const uint8_t *p, size_t n, int typ)
{
    static float buf[RAMKI * 2];
    float *wyj = NULL;
    size_t miejsce = 0;
    struct muz_zrodlo z;
    struct muz_przelicz *pr;
    if (muz_zrodlo_otworz(&z, typ, p, n) != 0)
        return;
    pr = muz_przelicz_nowe(z.czestotliwosc);
    for (int i = 0; i < KROKI && pr != NULL; i++) {
        size_t r = muz_zrodlo_czytaj(&z, buf, RAMKI);
        size_t m = muz_przelicz_maks(pr, r);
        if (r > RAMKI)
            abort();
        if (m > miejsce) {
            free(wyj);
            wyj = malloc(m * 2 * sizeof *wyj); /* exactly the room said: ASan sees a write beyond it */
            miejsce = m;
            if (wyj == NULL)
                abort();
        }
        if (muz_przelicz(pr, r == 0 ? NULL : buf, r, wyj, m) > m)
            abort();
        if (r == 0)
            break;
    }
    free(wyj);
    muz_przelicz_koniec(pr);
    muz_zrodlo_zamknij(&z);
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    struct k1_muz_opis o, w;
    uint8_t rek[K1_MUZ_OPIS_REKORD], *p;
    int typ;
    if (size < 1)
        return 0;
    typ = typy[data[0] % 4];
    p = malloc(size - 1 ? size - 1 : 1); /* exactly the file: ASan sees a read beyond it */
    memcpy(p, data + 1, size - 1);
    memset(&o, 0, sizeof o);
    if (muz_opis_pliku(p, size - 1, size - 1, typ, &o) == 0) {
        k1_muz_opis_zapisz(&o, rek);
        if (k1_muz_opis_czytaj(rek, sizeof rek, &w) != 0 || memcmp(&o, &w, sizeof o) != 0)
            abort();
    }
    if (k1_muz_opis_czytaj(p, size - 1, &w) == 0) { /* any bytes as a record: accepted means written back the same */
        k1_muz_opis_zapisz(&w, rek);
        if (size - 1 != sizeof rek || memcmp(rek, p, sizeof rek) != 0)
            abort();
    }
    dekoduj(p, size - 1, typ);
    free(p);
    return 0;
}
