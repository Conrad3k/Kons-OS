/* K1 — host test of the reader of an application's package (src/strefa/gosc/rozpakuj.c, gzip.c; 0.14.0 step 3, ADR 0070
 * T7): packages built here, header by header — good ones (GNU and POSIX ustar, the prefix field, long names of GNU and
 * pax) and NEGATIVE ones (every rule: ".." and absolute names, another folder, links and devices, the checksum, cut
 * short, no end, bytes after the end, repeats, a file without its folder, limits); the gzip part with stored blocks
 * (a bad CRC, bytes after the member, two members, too big). A bad package calls the callback not even once. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "k1_test_host.h"
#include "rozpakuj.h"

static uint8_t tar[1 << 20];
static size_t tn;

static void naglowek(const char *nazwa, char typ, size_t rozmiar, int gnu, const char *prefiks)
{
    uint8_t *h = tar + tn;
    unsigned long s = 0;
    memset(h, 0, 512);
    memcpy(h, nazwa, strlen(nazwa) < 100 ? strlen(nazwa) : 100);
    snprintf((char *)h + 100, 8, "%07o", typ == '5' ? 0755 : 0644);
    snprintf((char *)h + 108, 8, "%07o", 0);
    snprintf((char *)h + 116, 8, "%07o", 0);
    snprintf((char *)h + 124, 12, "%011zo", rozmiar);
    snprintf((char *)h + 136, 12, "%011o", 0);
    h[156] = (uint8_t)typ;
    memcpy(h + 257, gnu ? "ustar  \0" : "ustar\0" "00", 8);
    if (prefiks != NULL)
        memcpy(h + 345, prefiks, strlen(prefiks));
    memset(h + 148, ' ', 8);
    for (int i = 0; i < 512; i++)
        s += h[i];
    snprintf((char *)h + 148, 8, "%06lo", s);
    tn += 512;
}
static void dane(const void *d, size_t n)
{
    memcpy(tar + tn, d, n);
    memset(tar + tn + n, 0, (512 - n % 512) % 512);
    tn += (n + 511) / 512 * 512;
}
static void plik(const char *nazwa, const char *tresc, int gnu)
{
    naglowek(nazwa, '0', strlen(tresc), gnu, NULL);
    dane(tresc, strlen(tresc));
}
static void koniec(void)
{
    memset(tar + tn, 0, 1024);
    tn += 1024;
}
static void dobra_paczka(int gnu)
{
    tn = 0;
    naglowek("Discord/", '5', 0, gnu, NULL);
    plik("Discord/discord", "\x7f" "ELF program", gnu);
    tar[100 + 512 * 1 + 4] = '7'; /* 0644 → 0744: executable — the checksum again below */
    {
        uint8_t *h = tar + 512;
        unsigned long s = 0;
        memset(h + 148, ' ', 8);
        for (int i = 0; i < 512; i++)
            s += h[i];
        snprintf((char *)h + 148, 8, "%06lo", s);
    }
    plik("Discord/launcher.conf", "channel = \"stable\"\n", gnu);
    naglowek("Discord/zasoby/", '5', 0, gnu, NULL);
    plik("Discord/zasoby/a.png", "PNG", gnu);
    koniec();
}

struct zebrane {
    int ile, wykonywalne, katalogi, przerwij;
    char nazwy[16][300];
    size_t bajty;
};
static int zbierz(void *u, const struct rozp_wpis *w)
{
    struct zebrane *z = u;
    if (z->ile < 16)
        snprintf(z->nazwy[z->ile], 300, "%s", w->nazwa);
    z->ile++;
    z->wykonywalne += w->wykonywalny;
    z->katalogi += w->katalog;
    z->bajty += w->dl;
    return z->przerwij && z->ile == z->przerwij;
}
static int czytaj(struct zebrane *z)
{
    memset(z, 0, sizeof *z);
    return rozpakuj_tar(tar, tn, "Discord", zbierz, z);
}

static void dobre(void)
{
    struct zebrane z;
    for (int gnu = 0; gnu < 2; gnu++) {
        dobra_paczka(gnu);
        EXPECT(czytaj(&z) == ROZP_OK);
        EXPECT(z.ile == 5 && z.katalogi == 2 && z.wykonywalne == 1 && z.bajty == 12 + 19 + 3);
        EXPECT(strcmp(z.nazwy[0], "") == 0 && strcmp(z.nazwy[1], "discord") == 0 && strcmp(z.nazwy[4], "zasoby/a.png") == 0);
    }
    /* POSIX: the name split into prefix and name */
    tn = 0;
    naglowek("Discord/", '5', 0, 0, NULL);
    naglowek("plik", '0', 2, 0, "Discord");
    dane("ab", 2);
    koniec();
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 2 && strcmp(z.nazwy[1], "plik") == 0);
    /* GNU's long name ('L') and pax "path" + "size" */
    tn = 0;
    naglowek("Discord/", '5', 0, 1, NULL);
    naglowek("././@LongLink", 'L', 20, 1, NULL);
    dane("Discord/dluga-nazwa", 20);
    plik("Discord/dlu", "x", 1);
    {
        const char *p = "20 path=Discord/pax\n10 size=3\n17 mtime=12345.5\n";
        naglowek("PaxHeader", 'x', strlen(p), 0, NULL);
        dane(p, strlen(p));
        naglowek("Discord/nie-ta", '0', 0, 0, NULL); /* the size of the header: 0, the pax size: 3 */
        dane("xyz", 3);
    }
    koniec();
    EXPECT(czytaj(&z) == ROZP_OK && z.ile == 3 && strcmp(z.nazwy[1], "dluga-nazwa") == 0 &&
           strcmp(z.nazwy[2], "pax") == 0 && z.bajty == 4);
    /* the callback may stop: ROZP_ODMOWA */
    dobra_paczka(1);
    memset(&z, 0, sizeof z);
    z.przerwij = 2;
    EXPECT(rozpakuj_tar(tar, tn, "Discord", zbierz, &z) == ROZP_ODMOWA && z.ile == 2);
    EXPECT(rozpakuj_tar(tar, tn, "Discord", NULL, NULL) == ROZP_OK); /* only the rules */
}

/* One bad entry at the end of a good package: the result `kod`, and nothing called back. */
static void zla(const char *nazwa, char typ, int kod, int linia)
{
    struct zebrane z;
    int r;
    dobra_paczka(1);
    tn -= 1024;
    naglowek(nazwa, typ, typ == '0' ? 1 : 0, 1, NULL);
    if (typ == '0')
        dane("x", 1);
    koniec();
    r = czytaj(&z);
    if (r != kod || z.ile != 0)
        fprintf(stderr, "  (linia %d: %s typ %c → %d, wywołań %d)\n", linia, nazwa, typ ? typ : '0', r, z.ile);
    EXPECT(r == kod && z.ile == 0);
}
#define ZLA(n, t, k) zla(n, t, k, __LINE__)

static void zle(void)
{
    struct zebrane z;
    ZLA("Discord/../etc/passwd", '0', ROZP_NAZWA);
    ZLA("Discord/./x", '0', ROZP_NAZWA);
    ZLA("Discord//x", '0', ROZP_NAZWA);
    ZLA("/Discord/x", '0', ROZP_NAZWA);
    ZLA("Inny/x", '0', ROZP_NAZWA);
    ZLA("Discordx/y", '0', ROZP_NAZWA);
    ZLA("Discord", '0', ROZP_NAZWA);         /* the top folder as a file */
    ZLA("Discord/a\\b", '0', ROZP_NAZWA);
    ZLA("Discord/a\tb", '0', ROZP_NAZWA);
    ZLA("Discord/brak/x", '0', ROZP_NAZWA); /* its folder never came */
    ZLA("Discord/a/b/c/d/e/f/g/h/i", '0', ROZP_NAZWA);
    ZLA("Discord/discord", '0', ROZP_POWTORZONA);
    ZLA("Discord/zasoby", '0', ROZP_POWTORZONA); /* a file with a folder's name */
    ZLA("Discord/discord/", '5', ROZP_POWTORZONA);
    ZLA("Discord/dowiazanie", '2', ROZP_TYP);
    ZLA("Discord/twarde", '1', ROZP_TYP);
    ZLA("Discord/urzadzenie", '3', ROZP_TYP);
    ZLA("Discord/fifo", '6', ROZP_TYP);
    ZLA("Discord/rzadki", 'S', ROZP_TYP);
    /* the checksum, the magic, the size in base 256 */
    dobra_paczka(1);
    tar[512 + 10] ^= 1;
    EXPECT(czytaj(&z) == ROZP_SUMA && z.ile == 0);
    dobra_paczka(1);
    memcpy(tar + 257, "tsrau", 5);
    EXPECT(czytaj(&z) == ROZP_SUMA || z.ile == 0);
    /* cut short: not whole blocks, data past the end, no end block */
    dobra_paczka(1);
    EXPECT(rozpakuj_tar(tar, tn - 100, "Discord", zbierz, &z) == ROZP_OBCIETA);
    EXPECT(rozpakuj_tar(tar, 512 * 2, "Discord", NULL, NULL) == ROZP_OBCIETA);
    EXPECT(rozpakuj_tar(tar, tn - 1024, "Discord", NULL, NULL) == ROZP_OBCIETA);
    EXPECT(rozpakuj_tar(tar, 0, "Discord", NULL, NULL) == ROZP_OBCIETA);
    /* bytes after the end */
    dobra_paczka(1);
    tar[tn - 3] = 1;
    EXPECT(czytaj(&z) == ROZP_NAGLOWEK && z.ile == 0);
    /* a long name with nothing after it; a pax header with a wrong length */
    dobra_paczka(1);
    tn -= 1024;
    naglowek("././@LongLink", 'L', 10, 1, NULL);
    dane("Discord/x", 10);
    koniec();
    EXPECT(czytaj(&z) == ROZP_NAGLOWEK && z.ile == 0);
    dobra_paczka(1);
    tn -= 1024;
    naglowek("PaxHeader", 'x', 12, 0, NULL);
    dane("99 path=a/b\n", 12);
    koniec();
    EXPECT(czytaj(&z) == ROZP_NAGLOWEK && z.ile == 0);
    /* too many entries */
    tn = 0;
    naglowek("Discord/", '5', 0, 1, NULL);
    for (int i = 0; i < ROZP_WPISY_MAKS + 1; i++) {
        char n[40];
        snprintf(n, sizeof n, "Discord/k%d/", i);
        naglowek(n, '5', 0, 1, NULL);
    }
    koniec();
    EXPECT(czytaj(&z) == ROZP_LIMIT && z.ile == 0);
    /* a bad top folder asked for */
    dobra_paczka(1);
    EXPECT(rozpakuj_tar(tar, tn, "..", NULL, NULL) == ROZP_NAZWA);
    EXPECT(rozpakuj_tar(tar, tn, "a/b", NULL, NULL) == ROZP_NAZWA);
    EXPECT(rozpakuj_nazwa_dobra("a/b.c/d") && !rozpakuj_nazwa_dobra("a/") && !rozpakuj_nazwa_dobra("") &&
           !rozpakuj_nazwa_dobra("..") && rozpakuj_nazwa_dobra("...") && rozpakuj_nazwa_dobra(".a"));
}

/* gzip with stored deflate blocks (no compression): the header, blocks of at most 65535 B, CRC-32, the length */
static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t c = 0xffffffffu;
    for (size_t i = 0; i < n; i++) {
        c ^= p[i];
        for (int k = 0; k < 8; k++)
            c = (c >> 1) ^ (0xedb88320u & (0u - (c & 1)));
    }
    return ~c;
}
static size_t gzip(const uint8_t *d, size_t n, uint8_t *w)
{
    size_t p = 0, i = 0;
    uint32_t c = crc32(d, n);
    static const uint8_t nag[10] = { 0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3 };
    memcpy(w, nag, 10);
    p = 10;
    do {
        size_t k = n - i > 65535 ? 65535 : n - i;
        w[p++] = (uint8_t)(i + k == n);
        w[p++] = (uint8_t)k, w[p++] = (uint8_t)(k >> 8), w[p++] = (uint8_t)~k, w[p++] = (uint8_t)(~k >> 8);
        memcpy(w + p, d + i, k);
        p += k, i += k;
    } while (i < n);
    for (int k = 0; k < 4; k++)
        w[p++] = (uint8_t)(c >> (8 * k));
    for (int k = 0; k < 4; k++)
        w[p++] = (uint8_t)(n >> (8 * k));
    return p;
}

static void gzipy(void)
{
    static uint8_t gz[(1 << 20) + 4096], dwa[2 * ((1 << 20) + 4096)];
    uint8_t *w;
    size_t dl, n;
    struct zebrane z;
    dobra_paczka(1);
    n = gzip(tar, tn, gz);
    EXPECT(rozpakuj_gzip(gz, n, ROZP_TAR_MAKS, &w, &dl) == ROZP_OK && dl == tn && memcmp(w, tar, tn) == 0);
    if (w != NULL) {
        memset(&z, 0, sizeof z);
        EXPECT(rozpakuj_tar(w, dl, "Discord", zbierz, &z) == ROZP_OK && z.ile == 5);
        free(w);
    }
    EXPECT(rozpakuj_gzip(gz, n, tn - 1, &w, &dl) == ROZP_ZA_DUZA && w == NULL); /* more than allowed */
    gz[n - 6] ^= 1;                                                           /* the CRC */
    EXPECT(rozpakuj_gzip(gz, n, ROZP_TAR_MAKS, &w, &dl) == ROZP_GZIP && w == NULL);
    gz[n - 6] ^= 1;
    gz[n] = 0;
    EXPECT(rozpakuj_gzip(gz, n + 1, ROZP_TAR_MAKS, &w, &dl) != ROZP_OK && w == NULL); /* a byte after the member */
    memcpy(dwa, gz, n);
    memcpy(dwa + n, gz, n);
    EXPECT(rozpakuj_gzip(dwa, 2 * n, ROZP_TAR_MAKS, &w, &dl) != ROZP_OK && w == NULL); /* two members */
    EXPECT(rozpakuj_gzip(gz, n - 1, ROZP_TAR_MAKS, &w, &dl) == ROZP_GZIP);  /* cut */
    EXPECT(rozpakuj_gzip(gz, 0, ROZP_TAR_MAKS, &w, &dl) == ROZP_GZIP);
    gz[0] = 0;
    EXPECT(rozpakuj_gzip(gz, n, ROZP_TAR_MAKS, &w, &dl) == ROZP_GZIP); /* not gzip */
}

int main(void)
{
    dobre();
    zle();
    gzipy();
    return K1_TEST_KONIEC("test_rozpakuj");
}
