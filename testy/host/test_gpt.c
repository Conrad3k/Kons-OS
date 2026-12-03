/* Host test of the map of the disks (0.14.8 step 1, ADR 0072): the partition tables of other systems read into a map
 * (src/instalator/gpt_czytaj.c) and the map checked (src/wspolne/k1_mapa.c).
 *   test_gpt KATALOG   — the images of testy/host/obrazy_gpt.sh (sfdisk): Windows with BitLocker and free space, NTFS
 *                        and FAT data, Ubuntu, MBR, empty; changed here: a damaged first or second copy, both damaged,
 *                        partitions that overlap or leave the disk; K1's own table (k1_gpt_zbuduj) at 512 and 4096 B.
 * Every map the reader makes must pass nadzorca's check (the same invariant fuzz_gpt keeps); the check refuses a map
 * with any field changed out of its range. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gpt.h"
#include "gpt_czytaj.h"
#include "k1_bajty.h"
#include "k1_mapa.h"
#include "k1_test_host.h"

#define MIB (1024ull * 1024ull)

struct obraz {
    uint8_t *b;
    uint64_t n;
};

static int czytaj(void *ctx, uint64_t bajt, void *buf, uint32_t n)
{
    const struct obraz *o = ctx;
    if (bajt > o->n || n > o->n - bajt)
        return -1;
    memcpy(buf, o->b + bajt, n);
    return 0;
}

/* The image as a sparse file is 1 GiB: only what the reader reads is kept — the first and last 2 MiB and the starts of
 * the partitions; a read elsewhere gives zeros. */
static struct obraz wczytaj(const char *kat, const char *nazwa)
{
    char p[512];
    struct obraz o = { NULL, 0 };
    FILE *f;
    long dl;
    snprintf(p, sizeof p, "%s/%s", kat, nazwa);
    f = fopen(p, "rb");
    if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (dl = ftell(f)) <= 0) {
        fprintf(stderr, "brak obrazu %s\n", p);
        exit(2);
    }
    o.n = (uint64_t)dl;
    o.b = calloc(1, o.n);
    rewind(f);
    if (o.b == NULL || fread(o.b, 1, o.n, f) != o.n)
        exit(2);
    fclose(f);
    return o;
}

static struct k1_mapa_dysk mapa(const struct obraz *o, uint32_t sektor)
{
    struct k1_gpt_we we = { czytaj, (void *)o };
    struct k1_mapa_dysk d;
    struct k1_mapa pyt, m, wynik;
    memset(&d, 0, sizeof d);
    d.sektor = sektor;
    d.sektory = o->n / sektor;
    EXPECT(k1_gpt_czytaj(&we, &d) == 0);
    /* the invariant: whatever the reader makes, nadzorca's check takes */
    k1_mapa_pytanie(&pyt, 1, &d.sektor, &d.sektory);
    m = pyt;
    m.d[0] = d;
    EXPECT(k1_mapa_sprawdz(&m, sizeof m, &pyt, &wynik) == 0);
    return d;
}

/* The kinds of the segments, as "4:600B 0:205 5:101" (kind:MiB, B = BitLocker). */
static const char *rodzaje(const struct k1_mapa_dysk *d)
{
    static char b[512];
    size_t p = 0;
    int i;
    b[0] = '\0';
    for (i = 0; i < d->n; i++)
        p += (size_t)snprintf(b + p, sizeof b - p, "%s%d:%llu%s", i ? " " : "", d->c[i].rodzaj,
                              (unsigned long long)k1_mapa_mib(d->c[i].dl, d->sektor),
                              d->c[i].flagi & K1_CZ_FL_BITLOCKER ? "B" : "");
    return b;
}

static void popraw_crc(uint8_t *o, uint32_t sektor, uint64_t lba_naglowka)
{
    uint8_t *n = o + lba_naglowka * sektor;
    uint64_t wpisy = k1_c64(n + 72);
    k1_z32(n + 88, k1_crc32(o + wpisy * sektor, k1_c32(n + 80) * k1_c32(n + 84)));
    k1_z32(n + 16, 0);
    k1_z32(n + 16, k1_crc32(n, k1_c32(n + 12)));
}

static void obcy_system(const char *kat)
{
    struct obraz o = wczytaj(kat, "windows.img"), kopia;
    struct k1_mapa_dysk d = mapa(&o, 512);
    uint64_t ost = o.n / 512 - 1;
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == 0);
    EXPECT(strcmp(rodzaje(&d), "2:100 3:16 4:600B 0:205 5:101") == 0);
    if (strcmp(rodzaje(&d), "2:100 3:16 4:600B 0:205 5:101") != 0)
        fprintf(stderr, "windows.img: %s\n", rodzaje(&d));
    EXPECT(d.c[3].od == 1468416 && d.c[3].dl == 419840 && d.c[3].nr == 0 && d.c[4].nr == 4 && d.c[2].nr == 3);

    kopia.n = o.n;
    kopia.b = malloc(o.n);
    /* the first copy damaged (one byte of its header): read from the second */
    memcpy(kopia.b, o.b, o.n);
    kopia.b[512 + 40] ^= 1;
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == K1_MAPA_FL_KOPIA && strcmp(rodzaje(&d), "2:100 3:16 4:600B 0:205 5:101") == 0);
    /* the first copy's entries damaged (their CRC): the same */
    memcpy(kopia.b, o.b, o.n);
    kopia.b[2 * 512 + 128 + 33] ^= 1;
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == K1_MAPA_FL_KOPIA && d.n == 5);
    /* the second copy damaged */
    memcpy(kopia.b, o.b, o.n);
    kopia.b[ost * 512 + 24] ^= 1;
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == K1_MAPA_FL_KOPIA && d.n == 5);
    /* both: only the whole disk */
    kopia.b[512 + 40] ^= 1;
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_USZKODZONA && d.n == 0);
    /* two partitions overlap (MSR ends inside Windows), CRCs right: only the whole disk */
    memcpy(kopia.b, o.b, o.n);
    k1_z64(kopia.b + 2 * 512 + 128 + 40, 239616 + 10);
    popraw_crc(kopia.b, 512, 1);
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_USZKODZONA);
    /* a partition past the usable range (into the second copy's entries) */
    memcpy(kopia.b, o.b, o.n);
    k1_z64(kopia.b + 2 * 512 + 3 * 128 + 40, ost - 1);
    popraw_crc(kopia.b, 512, 1);
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_USZKODZONA);
    /* a header that says its entries lie over the partitions */
    memcpy(kopia.b, o.b, o.n);
    k1_z64(kopia.b + 512 + 72, 4096);
    popraw_crc(kopia.b, 512, 1);
    d = mapa(&kopia, 512);
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == K1_MAPA_FL_KOPIA); /* the first refused, the second read */
    /* a disk shorter than its table says (the image cut): the end is unreadable — an I/O error, no map */
    kopia.n = o.n - 4096;
    {
        struct k1_gpt_we we = { czytaj, &kopia };
        struct k1_mapa_dysk k;
        memset(&k, 0, sizeof k);
        k.sektor = 512;
        k.sektory = o.n / 512;
        EXPECT(k1_gpt_czytaj(&we, &k) == -1 && k.stan == K1_MAPA_NIEZNANA);
    }
    free(kopia.b);
    free(o.b);

    o = wczytaj(kat, "dane.img");
    d = mapa(&o, 512);
    EXPECT(d.stan == K1_MAPA_GPT && strcmp(rodzaje(&d), "4:300 6:300 0:422") == 0);
    if (strcmp(rodzaje(&d), "4:300 6:300 0:422") != 0)
        fprintf(stderr, "dane.img: %s\n", rodzaje(&d));
    free(o.b);
    o = wczytaj(kat, "ubuntu.img");
    d = mapa(&o, 512);
    EXPECT(d.stan == K1_MAPA_GPT && d.n == 2 && d.c[0].rodzaj == K1_CZ_EFI && d.c[1].rodzaj == K1_CZ_LINUX);
    free(o.b);
    o = wczytaj(kat, "mbr.img");
    d = mapa(&o, 512);
    EXPECT(d.stan == K1_MAPA_MBR && d.n == 0);
    free(o.b);
    o = wczytaj(kat, "pusty.img");
    d = mapa(&o, 512);
    EXPECT(d.stan == K1_MAPA_PUSTY && d.n == 0);
    /* a protective MBR without any GPT behind it: a damaged table, not an empty disk */
    o.b[510] = 0x55, o.b[511] = 0xaa, o.b[446 + 4] = 0xee;
    d = mapa(&o, 512);
    EXPECT(d.stan == K1_MAPA_USZKODZONA);
    free(o.b);
}

/* K1's own table (the installer's k1_gpt_zbuduj): K1-EFI and K1-DANE by their names, at 512 and 4096 B sectors. */
static void tablica_k1(uint32_t sektor)
{
    static uint8_t mbr[4096], glowny[4096], zapasowy[4096], wpisy[K1_GPT_WPISY_BAJTY];
    struct k1_gpt_uklad u;
    struct obraz o;
    struct k1_mapa_dysk d;
    uint8_t losowe[48];
    int i;
    for (i = 0; i < 48; i++)
        losowe[i] = (uint8_t)(i * 7 + 1);
    o.n = 8ull * 1024 * MIB;
    EXPECT(k1_gpt_uklad(o.n, sektor, &u) == 0);
    k1_gpt_zbuduj(&u, losowe, mbr, glowny, zapasowy, wpisy);
    /* only the two ends of the 8 GiB disk are needed: the reader's reads go there */
    o.b = calloc(1, o.n);
    if (o.b == NULL)
        exit(2);
    memcpy(o.b, mbr, sektor);
    memcpy(o.b + sektor, glowny, sektor);
    memcpy(o.b + 2 * sektor, wpisy, sizeof wpisy);
    memcpy(o.b + (u.sektory - 1 - u.wpisy_sektory) * sektor, wpisy, sizeof wpisy);
    memcpy(o.b + (u.sektory - 1) * sektor, zapasowy, sektor);
    d = mapa(&o, sektor);
    EXPECT(d.stan == K1_MAPA_GPT && d.flagi == 0 && d.n == 2);
    EXPECT(d.c[0].rodzaj == K1_CZ_K1_EFI && d.c[0].od == u.efi_od && k1_mapa_mib(d.c[0].dl, sektor) == K1_GPT_EFI_MIB);
    EXPECT(d.c[1].rodzaj == K1_CZ_K1_DANE && d.c[1].od == u.dane_od && d.c[1].nr == 2);
    /* a name longer than "K1-EFI" (K1-EFIX) is not K1's */
    k1_z16(wpisy + 56 + 12, 'X');
    memcpy(o.b + 2 * sektor, wpisy, sizeof wpisy);
    k1_z32(o.b + sektor + 88, k1_crc32(wpisy, sizeof wpisy));
    k1_z32(o.b + sektor + 16, 0);
    k1_z32(o.b + sektor + 16, k1_crc32(o.b + sektor, 92));
    d = mapa(&o, sektor);
    EXPECT(d.stan == K1_MAPA_GPT && (d.flagi & K1_MAPA_FL_KOPIA) && d.c[0].rodzaj == K1_CZ_EFI);
    free(o.b);
}

/* nadzorca's check: a good map, then one field at a time out of its range. */
static void sprawdzenie(void)
{
    struct k1_mapa pyt, m, w;
    uint32_t sektor[2] = { 512, 4096 };
    uint64_t sektory[2] = { 2097152, 262144 };
    struct k1_mapa_dysk *d;
    k1_mapa_pytanie(&pyt, 2, sektor, sektory);
    m = pyt;
    d = &m.d[0];
    d->stan = K1_MAPA_GPT;
    d->n = 3;
    d->c[0] = (struct k1_mapa_czesc){ 2048, 204800, K1_CZ_EFI, 0, 1, { 0 } };
    d->c[1] = (struct k1_mapa_czesc){ 206848, 409600, K1_CZ_WOLNE, 0, 0, { 0 } };
    d->c[2] = (struct k1_mapa_czesc){ 616448, 1000, K1_CZ_WINDOWS, K1_CZ_FL_BITLOCKER, 2, { 0 } };
    m.d[1].stan = K1_MAPA_PUSTY;
    EXPECT(k1_mapa_sprawdz(&m, sizeof m, &pyt, &w) == 0 && memcmp(&m, &w, sizeof m) == 0);
    EXPECT(k1_mapa_sprawdz(&m, sizeof m - 1, &pyt, &w) == -1);
#define ZLE(zmiana)                                                                                                    \
    do {                                                                                                               \
        struct k1_mapa z = m;                                                                                          \
        zmiana;                                                                                                        \
        EXPECT(k1_mapa_sprawdz(&z, sizeof z, &pyt, &w) == -1 && w.magia == 0);                                         \
    } while (0)
    ZLE(z.magia++);
    ZLE(z.wersja = 2);
    ZLE(z.n = 3);
    ZLE(z.zero = 1);
    ZLE(z.d[0].sektor = 4096);
    ZLE(z.d[0].sektory++);
    ZLE(z.d[0].stan = K1_MAPA_STAN_MAKS + 1);
    ZLE(z.d[0].flagi = 4);
    ZLE(z.d[0].n = K1_MAPA_CZESCI + 1);
    ZLE(z.d[0].zero = 1);
    ZLE(z.d[1].n = 1);                                 /* segments only with GPT */
    ZLE(z.d[1].flagi = K1_MAPA_FL_KOPIA);
    ZLE(z.d[0].c[3].od = 1);                           /* an unused segment not zero */
    ZLE(z.d[2].sektor = 1);                            /* a disk beyond n not zero */
    ZLE(z.d[0].c[0].rodzaj = K1_CZ_RODZAJ_MAKS + 1);
    ZLE(z.d[0].c[0].nr = 0);                           /* a partition without its entry */
    ZLE(z.d[0].c[2].nr = 1);                           /* the same entry twice */
    ZLE(z.d[0].c[1].nr = 3);                           /* free space with an entry */
    ZLE(z.d[0].c[1].od += 1);                          /* free space off a MiB boundary */
    ZLE(z.d[0].c[1].dl = 2047);
    ZLE(z.d[0].c[0].flagi = K1_CZ_FL_BITLOCKER);       /* BitLocker on a partition that is not Windows */
    ZLE(z.d[0].c[2].flagi = 2);
    ZLE(z.d[0].c[0].zero[4] = 1);
    ZLE(z.d[0].c[0].dl = 0);
    ZLE(z.d[0].c[0].od = 0);                           /* over the protective MBR */
    ZLE(z.d[0].c[1].od = 4096);                        /* overlapping the one before */
    ZLE(z.d[0].c[2].dl = 2097152);                     /* past the end of the disk */
    ZLE(z.d[0].c[2].od = 2097152);
    ZLE(z.d[0].c[2].dl = UINT64_MAX);
#undef ZLE
    EXPECT(strcmp(k1_mapa_nazwa(K1_CZ_WIN_ODZYSK), "Odzyskiwanie Windows") == 0 && strcmp(k1_mapa_nazwa(99), "") == 0);
    EXPECT(k1_mapa_mib(262144, 4096) == 1024 && k1_mapa_mib(2047, 512) == 0);
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "użycie: test_gpt KATALOG (testy/host/obrazy_gpt.sh)\n");
        return 2;
    }
    obcy_system(argv[1]);
    tablica_k1(512);
    tablica_k1(4096);
    sprawdzenie();
    return K1_TEST_KONIEC("test_gpt");
}
