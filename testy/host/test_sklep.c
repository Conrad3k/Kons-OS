/* Host test of the Sklep's catalog (0.14.0 step 2a, ADR 0066 pkt 5, T5, T6): k1_sklep.c and its signature — built and
 * read back field by field; empty catalog; NEGATIVE: a changed byte, a signature of another key, unsigned, a wrong length,
 * format 2, entries out of order or twice, zone 0, a line that is not an image line, a line with bytes after it (a slot's
 * image), a NUL inside the line, bytes after the line, reserved bytes, too many entries; fresh for 7 days (a time ahead
 * counts as fresh); the base image's hash; the waiting of an image (ADR 0056 D1: A): a new line waits 20 minutes from
 * when K1 saw it, the same line after that is confirmed, a changed line waits again, a withdrawn one is forgotten, a
 * clock that went back does not confirm. */
#include <string.h>

#include "k1_manifest.h"
#include "k1_ogloszenie.h"
#include "k1_sklep.h"
#include "k1_sklep_podpis.h"
#include "k1_test_host.h"
#include "monocypher.h"

#define LINIA_A "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef 768 3158016 0\n"
#define LINIA_B "fedcba9876543210fedcba9876543210fedcba9876543210fedcba9876543210 2 12288 0\n"
#define BAZA "00112233445566778899aabbccddeeff00112233445566778899aabbccddeeff"

static uint8_t tajny[64], pub[32], tajny2[64], pub2[32];

static void klucze(void)
{
    uint8_t z[32];
    memset(z, 7, sizeof z);
    crypto_eddsa_key_pair(tajny, pub, z);
    memset(z, 9, sizeof z);
    crypto_eddsa_key_pair(tajny2, pub2, z);
}

static void wpis(struct k1_sklep *s, uint32_t nr, const char *linia)
{
    struct k1_sklep_wpis *w = &s->w[s->n++];
    w->nr = nr;
    w->dl = (uint32_t)strlen(linia);
    memcpy(w->linia, linia, w->dl);
}

/* a catalog of release 0.14.0 with two entries, signed by `klucz` (NULL: unsigned); its bytes */
static size_t zbuduj(uint8_t *b, size_t maks, const uint8_t *klucz_tajny, const uint8_t *klucz_pub)
{
    struct k1_sklep s;
    size_t n;
    int i;
    memset(&s, 0, sizeof s);
    s.wersja = 0x000e00;
    s.podpisano = 1800000000;
    for (i = 0; i < 32; i++)
        s.baza[i] = (uint8_t)(i % 16 * 0x11);
    if (klucz_pub != NULL)
        k1_klucz_id(klucz_pub, s.klucz_id);
    wpis(&s, 6, LINIA_A);
    wpis(&s, 7, LINIA_B);
    n = k1_sklep_zbuduj(&s, b, maks);
    if (n > 0)
        k1_sklep_podpisz(b, n, klucz_tajny);
    return n > 0 ? n + 64 : 0;
}

static void czytanie(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS], c[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    size_t n = zbuduj(b, sizeof b, tajny, pub);
    const struct k1_sklep_wpis *w;
    EXPECT(n == K1_SKLEP_NAGLOWEK + 2 * K1_SKLEP_WPIS + 64);
    EXPECT(k1_sklep_czytaj(b, n, &s) == 0);
    EXPECT(s.wersja == 0x000e00 && s.podpisano == 1800000000 && s.n == 2 && s.dl == n - 64);
    EXPECT(k1_sklep_ta_sama_baza(BAZA, s.baza) && !k1_sklep_ta_sama_baza(LINIA_A, s.baza));
    w = k1_sklep_wpis(&s, 6);
    EXPECT(w != NULL && strcmp(w->linia, LINIA_A) == 0 && w->o.bloki == 768 && w->o.bajty == 3158016);
    EXPECT(k1_sklep_wpis(&s, 7) != NULL && k1_sklep_wpis(&s, 5) == NULL);
    EXPECT(k1_sklep_sprawdz_podpis(b, n, pub) == 0);
    EXPECT(k1_sklep_sprawdz_podpis(b, n, pub2) != 0); /* NEGATIVE: another key */
    memcpy(c, b, n);
    c[K1_SKLEP_NAGLOWEK + 10] ^= 1; /* NEGATIVE: a changed byte of a line (still a line: a hex digit) */
    EXPECT(k1_sklep_sprawdz_podpis(c, n, pub) != 0);
    memcpy(c, b, n);
    c[n - 1] ^= 1;
    EXPECT(k1_sklep_czytaj(c, n, &s) == 0 && k1_sklep_sprawdz_podpis(c, n, pub) != 0);
    EXPECT(k1_sklep_czytaj(b, n - 1, &s) != 0 && k1_sklep_czytaj(b, n + 1, &s) != 0); /* NEGATIVE: lengths */
    n = zbuduj(c, sizeof c, NULL, NULL); /* NEGATIVE: unsigned (a developer build) */
    EXPECT(n > 0 && k1_sklep_czytaj(c, n, &s) == 0 && k1_sklep_sprawdz_podpis(c, n, pub) != 0);
}

/* the bytes `b` (n) with one change at `od` (32 bits): read back -1 */
static int zle_po_zmianie(const uint8_t *b, size_t n, size_t od, uint32_t wartosc)
{
    static uint8_t c[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    memcpy(c, b, n);
    c[od] = (uint8_t)wartosc, c[od + 1] = (uint8_t)(wartosc >> 8), c[od + 2] = (uint8_t)(wartosc >> 16),
    c[od + 3] = (uint8_t)(wartosc >> 24);
    return k1_sklep_czytaj(c, n, &s) != 0;
}

static void negatywne(void)
{
    static uint8_t b[K1_SKLEP_BAJTY_MAKS];
    struct k1_sklep s;
    size_t n = zbuduj(b, sizeof b, tajny, pub), w1 = K1_SKLEP_NAGLOWEK, w2 = w1 + K1_SKLEP_WPIS;
    EXPECT(zle_po_zmianie(b, n, 4, 2));              /* format 2 */
    EXPECT(zle_po_zmianie(b, n, 8, 0));              /* version 0 */
    EXPECT(zle_po_zmianie(b, n, 12, 3));             /* n against the length */
    EXPECT(zle_po_zmianie(b, n, 16, 0) && zle_po_zmianie(b, n, 20, 0) == 0); /* signed at 0; its high half may be 0 */
    EXPECT(zle_po_zmianie(b, n, 64, (uint32_t)(n - 60))); /* dl */
    EXPECT(zle_po_zmianie(b, n, 100, 1));            /* reserved */
    EXPECT(zle_po_zmianie(b, n, w2, 6));             /* the same zone twice */
    EXPECT(zle_po_zmianie(b, n, w2, 5));             /* out of order */
    EXPECT(zle_po_zmianie(b, n, w1, 0));             /* zone 0 */
    EXPECT(zle_po_zmianie(b, n, w1, 256));           /* past 255 */
    EXPECT(zle_po_zmianie(b, n, w1 + 4, 0));         /* an empty line */
    EXPECT(zle_po_zmianie(b, n, w1 + 4, K1_SKLEP_LINIA_MAKS + 1));
    EXPECT(zle_po_zmianie(b, n, w1 + 4, (uint32_t)strlen(LINIA_A) - 1)); /* the line without its end */
    EXPECT(zle_po_zmianie(b, n, w1 + 8 + 70, 0x20202020u)); /* the numbers broken */
    EXPECT(zle_po_zmianie(b, n, w1 + 120, 1));       /* bytes after the line */
    EXPECT(zle_po_zmianie(b, n, w1 + 8, 0x41414141u)); /* not hex lowercase */
    {
        struct k1_sklep t;
        static uint8_t c[K1_SKLEP_BAJTY_MAKS];
        memset(&t, 0, sizeof t);
        t.wersja = 1, t.podpisano = 1;
        wpis(&t, 6, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef 768 3158016 4096\n");
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* NEGATIVE: an image of a slot (bytes after it) */
        memset(&t, 0, sizeof t);
        t.wersja = 1, t.podpisano = 1;
        wpis(&t, 6, LINIA_A);
        t.w[0].linia[3] = '\0';
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* NEGATIVE: a NUL in the line */
        memset(&t, 0, sizeof t);
        t.wersja = 1, t.podpisano = 1;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == K1_SKLEP_NAGLOWEK); /* empty: the Sklep before its first application */
        k1_sklep_podpisz(c, K1_SKLEP_NAGLOWEK, tajny);
        EXPECT(k1_sklep_czytaj(c, K1_SKLEP_NAGLOWEK + 64, &s) == 0 && s.n == 0);
        t.n = K1_SKLEP_MAKS + 1;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0);
        t.n = 0, t.podpisano = 0;
        EXPECT(k1_sklep_zbuduj(&t, c, sizeof c) == 0); /* never without the time of signing */
        t.podpisano = 1;
        EXPECT(k1_sklep_zbuduj(&t, c, K1_SKLEP_NAGLOWEK + 63) == 0); /* no room for the signature */
    }
}

static void swiezosc(void)
{
    struct k1_sklep s;
    memset(&s, 0, sizeof s);
    s.podpisano = 1000000;
    EXPECT(k1_sklep_swiezy(&s, 1000000) && k1_sklep_swiezy(&s, 1000000 + K1_OGL_WAZNE));
    EXPECT(!k1_sklep_swiezy(&s, 1000000 + K1_OGL_WAZNE + 1));
    EXPECT(k1_sklep_swiezy(&s, 5)); /* K1's clock behind */
    s.podpisano = 0;
    EXPECT(!k1_sklep_swiezy(&s, 0));
}

static void zwloka(void)
{
    struct k1_sklep_zwloka z;
    memset(&z, 0, sizeof z);
    EXPECT(k1_sklep_zwloka_zostalo(&z, 100) == 0);
    EXPECT(k1_sklep_zwloka(&z, LINIA_A, 1000) == 0 && z.widziane == 1000);
    EXPECT(k1_sklep_zwloka_zostalo(&z, 1000) == K1_OGL_ZWLOKA && k1_sklep_zwloka_zostalo(&z, 1600) == K1_OGL_ZWLOKA - 600);
    EXPECT(k1_sklep_zwloka(&z, LINIA_A, 1000 + K1_OGL_ZWLOKA - 1) == 0);
    EXPECT(k1_sklep_zwloka(&z, LINIA_A, 999) == 0 && k1_sklep_zwloka_zostalo(&z, 999) == K1_OGL_ZWLOKA); /* clock back */
    EXPECT(k1_sklep_zwloka(&z, LINIA_A, 1000 + K1_OGL_ZWLOKA) == 1 && k1_sklep_zwloka_zostalo(&z, 1) == 0);
    EXPECT(k1_sklep_zwloka(&z, LINIA_A, 5) == 1); /* confirmed stays confirmed for the same line */
    EXPECT(k1_sklep_zwloka(&z, LINIA_B, 9000) == 0 && z.widziane == 9000); /* a new image waits again */
    EXPECT(k1_sklep_zwloka(&z, NULL, 9500) == 0 && z.linia[0] == '\0'); /* withdrawn: forgotten */
    EXPECT(k1_sklep_zwloka(&z, LINIA_B, 9600) == 0 && z.widziane == 9600); /* back: waits from the start */
}

/* 0.14.0 step 2b: the two places after a start — every state a stopped job can leave (the order of sklep_obrazy.c). */
static int miejsca(int l0, int l1, int nowy, int biezace, int nowe, int s0, int s1, int znacznik)
{
    const int l[2] = { l0, l1 };
    struct k1_sklep_miejsca m;
    k1_sklep_miejsca(l, nowy, &m);
    return m.biezace == biezace && m.nowe == nowe && m.sprzatac[0] == s0 && m.sprzatac[1] == s1 && m.znacznik == znacznik;
}

static void dwa_miejsca(void)
{
    EXPECT(miejsca(0, 0, -1, -1, -1, 1, 1, 0)); /* not installed: whatever pieces there are, go */
    EXPECT(miejsca(1, 0, -1, 0, -1, 0, 1, 0));  /* installed in place 0: the other place is tidied */
    EXPECT(miejsca(0, 1, -1, 1, -1, 1, 0, 0));  /* after a switch it runs from place 1 */
    EXPECT(miejsca(1, 1, -1, 0, -1, 0, 1, 0));  /* NEGATIVE: two lines and no mark (never left) — place 0's stays */
    EXPECT(miejsca(1, 1, 1, 0, 1, 0, 0, 0));    /* an update downloaded into place 1: waits for its first start */
    EXPECT(miejsca(1, 1, 0, 1, 0, 0, 0, 0));    /* …into place 0, the application running from place 1 */
    EXPECT(miejsca(1, 0, 1, 0, -1, 0, 1, 1));   /* the download into place 1 stopped (or a rollback after its line) */
    EXPECT(miejsca(0, 1, 1, 1, -1, 1, 0, 1));   /* the switch stopped after the old line went: the new one is it */
    EXPECT(miejsca(0, 0, 1, -1, -1, 1, 1, 1));  /* NEGATIVE: a mark and no line at all */
    EXPECT(miejsca(1, 0, 2, 0, -1, 0, 1, 1));   /* NEGATIVE: a mark of no place — deleted */
    EXPECT(miejsca(0, 0, 2, -1, -1, 1, 1, 1));
}

int main(void)
{
    dwa_miejsca();
    klucze();
    czytanie();
    negatywne();
    swiezosc();
    zwloka();
    return K1_TEST_KONIEC("test_sklep");
}
