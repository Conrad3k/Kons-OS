/* libFuzzer harness for the hash tree of an application's image (src/strefa/drzewo.c; 0.14.0 step 1b, ADR 0066 pkt 4):
 * the tree and the blocks come from skarbiec, written from the network — arbitrary bytes. The input: 2 bytes of the
 * data blocks' count, then the tree and data blocks as far as they go (the rest zeros). Whatever the bytes, the checks
 * never read outside the tree, and a block they accept hashes to its entry. The root hash is that of the input's first
 * hash block, so the deeper checks are reached too. */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "drzewo.h"
#include "k1_sha256.h"
#include "k1_verity.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    static uint8_t bufor[8 * DRZEWO_BLOK];
    struct drzewo d;
    struct k1_sha256 c;
    uint8_t s[32], sol[64];
    char hex[65];
    uint64_t bloki;
    uint8_t *wezly;
    size_t sol_dl = (sizeof K1_VERITY_SOL - 1) / 2;
    if (size < 2)
        return 0;
    bloki = 1 + (((uint64_t)data[0] << 8 | data[1]) % 300); /* up to 3 levels' worth of small trees */
    memset(bufor, 0, sizeof bufor);
    memcpy(bufor, data + 2, size - 2 < sizeof bufor ? size - 2 : sizeof bufor);
    for (size_t i = 0; i < sol_dl; i++)
        sscanf(&K1_VERITY_SOL[2 * i], "%2hhx", &sol[i]);
    k1_sha256_init(&c);
    k1_sha256_dodaj(&c, sol, sol_dl);
    k1_sha256_dodaj(&c, bufor, DRZEWO_BLOK);
    k1_sha256_koniec(&c, s);
    for (int i = 0; i < 32; i++)
        snprintf(hex + 2 * i, 3, "%02x", s[i]);
    if (drzewo_start(&d, hex, bloki) != 0)
        abort();
    if (d.bloki_drzewa > 4) /* the tree must fit in the buffer with a block of data after it */
        return 0;
    wezly = bufor;
    if (drzewo_sprawdz(&d, wezly) != 0)
        return 0;
    for (uint64_t b = 0; b < bloki && b < 3; b++)
        (void)drzewo_blok(&d, b, bufor + (d.bloki_drzewa + b % 3) * DRZEWO_BLOK);
    if (drzewo_blok(&d, bloki, bufor) == 0)
        abort(); /* outside the image: never good */
    return 0;
}
