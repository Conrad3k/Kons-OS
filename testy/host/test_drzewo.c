/* K1 — host test: the hash tree of an application's image in the VMM (src/strefa/drzewo.c; 0.14.0 step 1b, ADR 0066
 * pkt 4, T4) against images made by veritysetup with the options of scripts/wspolne.sh (testy/host/obrazy_drzewa.sh):
 * the same tree and root hash as dm-verity's, every block good; NEGATIVE: a changed byte in a data block, in each level
 * of the tree, a tree cut short, another root hash, a block outside the image. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "drzewo.h"
#include "k1_test_host.h"

static uint8_t *wczytaj(const char *katalog, unsigned n, const char *rozsz, size_t *dl)
{
    char p[512];
    FILE *f;
    uint8_t *b;
    long r;
    snprintf(p, sizeof p, "%s/b%u.%s", katalog, n, rozsz);
    f = fopen(p, "rb");
    if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (r = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0)
        exit(2);
    b = calloc(1, (size_t)r + 1);
    if (b == NULL || fread(b, 1, (size_t)r, f) != (size_t)r)
        exit(2);
    fclose(f);
    *dl = (size_t)r;
    return b;
}

/* Every data block of the image checked: the number of wrong ones. */
static uint64_t zle_bloki(const struct drzewo *d, const uint8_t *obraz)
{
    uint64_t zle = 0;
    for (uint64_t b = 0; b < d->bloki; b++)
        zle += drzewo_blok(d, b, obraz + b * DRZEWO_BLOK) != 0;
    return zle;
}

static void obraz(const char *katalog, unsigned n)
{
    size_t dl, dl_s;
    uint8_t *o = wczytaj(katalog, n, "img", &dl), *drz;
    char *skrot = (char *)wczytaj(katalog, n, "skrot", &dl_s), inny[65];
    struct drzewo d;
    EXPECT(drzewo_start(&d, skrot, n) == 0);
    EXPECT(dl == (size_t)(n + d.bloki_drzewa) * DRZEWO_BLOK); /* veritysetup wrote exactly this layout */
    drz = o + (size_t)n * DRZEWO_BLOK;
    EXPECT(drzewo_blok(&d, 0, o) != 0); /* before the tree is checked: nothing is good */
    EXPECT(drzewo_sprawdz(&d, drz) == 0);
    EXPECT(zle_bloki(&d, o) == 0);
    EXPECT(drzewo_blok(&d, n, o) != 0); /* NEGATIVE: outside the image */
    /* NEGATIVE: a changed byte in the first, the middle and the last data block — that block only */
    for (unsigned k = 0; k < 3; k++) {
        uint64_t b = k == 0 ? 0 : k == 1 ? n / 2 : n - 1;
        o[b * DRZEWO_BLOK + 1234] ^= 0x10;
        EXPECT(drzewo_blok(&d, b, o + b * DRZEWO_BLOK) != 0);
        EXPECT(zle_bloki(&d, o) == 1);
        o[b * DRZEWO_BLOK + 1234] ^= 0x10;
    }
    /* NEGATIVE: a changed byte in each hash block (every level): the whole tree is refused */
    for (uint64_t b = 0; b < d.bloki_drzewa; b++) {
        struct drzewo e;
        drz[b * DRZEWO_BLOK + 17] ^= 1;
        EXPECT(drzewo_start(&e, skrot, n) == 0 && drzewo_sprawdz(&e, drz) != 0 && drzewo_blok(&e, 0, o) != 0);
        drz[b * DRZEWO_BLOK + 17] ^= 1;
    }
    /* NEGATIVE: another root hash (one digit) */
    snprintf(inny, sizeof inny, "%s", skrot);
    inny[63] = inny[63] == '0' ? '1' : '0';
    {
        struct drzewo e;
        EXPECT(drzewo_start(&e, inny, n) == 0);
        EXPECT(n == 1 ? drzewo_sprawdz(&e, drz) == 0 && drzewo_blok(&e, 0, o) != 0 : drzewo_sprawdz(&e, drz) != 0);
    }
    /* NEGATIVE: one block less across a level's edge (129 → 128, 16385 → 16384): another layout — the tree is refused
     * or (129 → 128: the old top block taken for level 0) not one data block good. (Fewer blocks with the same layout
     * are the image's first blocks — good, and only those.) */
    if (n == 129 || n == 16385) {
        struct drzewo e;
        EXPECT(drzewo_start(&e, skrot, n - 1) == 0 && (drzewo_sprawdz(&e, drz) != 0 || zle_bloki(&e, o) == n - 1));
    }
    free(o);
    free(skrot);
}

int main(int argc, char **argv)
{
    static const unsigned n[] = { 1, 2, 128, 129, 16385 };
    struct drzewo d;
    if (argc != 2)
        return 2;
    for (size_t i = 0; i < sizeof n / sizeof n[0]; i++)
        obraz(argv[1], n[i]);
    /* the layout: levels and their blocks as dm-verity counts them */
    EXPECT(drzewo_start(&d, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", 129) == 0);
    EXPECT(d.poziomy == 2 && d.bloki_drzewa == 3 && d.poczatek[1] == 0 && d.poczatek[0] == 1);
    EXPECT(drzewo_start(&d, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", 262144) == 0);
    EXPECT(d.poziomy == 3 && d.bloki_drzewa == 2048 + 16 + 1); /* 1 GiB of data */
    /* NEGATIVE: the root hash's shape, no blocks, too many */
    EXPECT(drzewo_start(&d, "0123456789ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef", 2) != 0);
    EXPECT(drzewo_start(&d, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcde", 2) != 0);
    EXPECT(drzewo_start(&d, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0", 2) != 0);
    EXPECT(drzewo_start(&d, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", 0) != 0);
    EXPECT(drzewo_start(&d, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef", (1ull << 40) + 1) != 0);
    EXPECT(drzewo_start(&d, NULL, 2) != 0 && drzewo_sprawdz(&d, NULL) != 0);
    return K1_TEST_KONIEC("test_drzewo");
}
