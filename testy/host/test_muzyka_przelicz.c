/* K1 — host test of music: the change of rate (przelicz.c) and the tags (tagi.c) (0.17.5, ADR 0084). Part of
 * test_muzyka (test_muzyka.h). The change of rate is measured as sound: a tone in, the same tone out at 48 kHz (its
 * error against the ideal sine), a tone above 24 kHz gone, the number of frames exact. */
#define K1_TEST_CZESC
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "dekoder_muzyki.h"
#include "k1_test_host.h"
#include "test_muzyka.h"

/* `s` seconds of a tone of `hz` at `a` and rate `czest` through przelicz, in uneven blocks; the frames out into *wyj */
static size_t przez(uint32_t czest, double hz, double a, double s, float **wyj)
{
    size_t n = (size_t)(s * czest), dalo = 0, od = 0, miejsce = (size_t)(s * 48000) + 64;
    float *wej = malloc(n * 2 * sizeof *wej);
    struct muz_przelicz *p = muz_przelicz_nowe(czest);
    *wyj = malloc(miejsce * 2 * sizeof **wyj);
    if (wej == NULL || p == NULL || *wyj == NULL)
        exit(2);
    for (size_t i = 0; i < n; i++)
        wej[2 * i] = wej[2 * i + 1] = (float)(a * sin(2 * M_PI * hz * (double)i / czest));
    while (od < n) {
        size_t ile = n - od < 777 ? n - od : 777, maks = muz_przelicz_maks(p, ile);
        size_t d = muz_przelicz(p, wej + od * 2, ile, *wyj + dalo * 2, miejsce - dalo);
        EXPECT(d <= maks);
        dalo += d;
        od += ile;
    }
    EXPECT(muz_przelicz_maks(p, 0) <= miejsce - dalo);
    dalo += muz_przelicz(p, NULL, 0, *wyj + dalo * 2, miejsce - dalo);
    muz_przelicz_koniec(p);
    free(wej);
    return dalo;
}

/* The largest difference from the ideal sine at 48 kHz (and between the channels), away from both ends */
static double blad(const float *w, size_t n, double hz, double a)
{
    double m = 0;
    for (size_t k = n / 8; k < n - n / 8; k++) {
        double e = fabs(w[2 * k] - a * sin(2 * M_PI * hz * (double)k / 48000));
        m = e > m ? e : m;
        EXPECT(w[2 * k] == w[2 * k + 1]);
    }
    return m;
}

static double szczyt(const float *w, size_t n)
{
    double m = 0;
    for (size_t k = n / 8; k < n - n / 8; k++)
        m = fabs(w[2 * k]) > m ? fabs(w[2 * k]) : m;
    return m;
}

void przeliczanie(void)
{
    float *w, wej[64], wyj[64];
    struct muz_przelicz *p = muz_przelicz_nowe(48000);
    size_t n;
    double e;
    /* 48 kHz: the samples as they are */
    for (int i = 0; i < 64; i++)
        wej[i] = (float)i / 64.0f - 0.37f;
    EXPECT(p != NULL && muz_przelicz(p, wej, 32, wyj, 32) == 32 && memcmp(wej, wyj, sizeof wej) == 0);
    EXPECT(muz_przelicz(p, NULL, 0, wyj, 32) == 0);
    muz_przelicz_koniec(p);
    EXPECT(muz_przelicz_nowe(K1_MUZ_CZEST_MIN - 1) == NULL && muz_przelicz_nowe(K1_MUZ_CZEST_MAKS + 1) == NULL);
    muz_przelicz_koniec(muz_przelicz_nowe(K1_MUZ_CZEST_MIN));
    muz_przelicz_koniec(muz_przelicz_nowe(K1_MUZ_CZEST_MAKS));
    /* 44.1 kHz: exactly the frames the length makes (2 s → 96000), a 1 kHz tone as it was */
    n = przez(44100, 1000, 0.5, 2.0, &w);
    e = blad(w, n, 1000, 0.5);
    EXPECT(n == 96000);
    EXPECT(e < 1e-4); /* −80 dB of the tone */
    printf("44,1 kHz → 48 kHz: 1 kHz, błąd %.1e\n", e);
    free(w);
    n = przez(44100, 20000, 0.5, 0.5, &w); /* the top of what is heard: flat */
    EXPECT(n == 24000 && fabs(szczyt(w, n) - 0.5) < 0.005);
    free(w);
    /* 96 kHz: 20 kHz stays, 30 kHz (above 24 kHz: it cannot be at 48 kHz) goes */
    n = przez(96000, 20000, 0.5, 0.5, &w);
    EXPECT(n == 24000 && fabs(szczyt(w, n) - 0.5) < 0.005);
    free(w);
    n = przez(96000, 30000, 0.5, 0.5, &w);
    e = szczyt(w, n);
    EXPECT(n == 24000 && e < 0.5e-4); /* below −80 dB */
    printf("96 kHz → 48 kHz: 30 kHz zostaje %.1e\n", e);
    free(w);
    n = przez(192000, 1000, 0.5, 0.25, &w);
    EXPECT(n == 12000 && blad(w, n, 1000, 0.5) < 1e-4);
    free(w);
    n = przez(22050, 440, 0.5, 1.0, &w);
    EXPECT(n == 48000 && blad(w, n, 440, 0.5) < 1e-4);
    free(w);
    n = przez(8000, 440, 0.5, 0.25, &w);
    EXPECT(n == 12000);
    free(w);
}

/* ---- tags ---- */

static size_t ramka23(uint8_t *b, const char *id, const uint8_t *d, size_t n)
{
    memcpy(b, id, 4);
    b[4] = (uint8_t)(n >> 24), b[5] = (uint8_t)(n >> 16), b[6] = (uint8_t)(n >> 8), b[7] = (uint8_t)n;
    b[8] = b[9] = 0;
    memcpy(b + 10, d, n);
    return 10 + n;
}

static void id3v2(void)
{
    static const uint8_t tytul[] = { 1, 0xff, 0xfe, 'Z', 0, 0x7c, 0x01 };            /* UTF-16 with its mark: "Zż" */
    static const uint8_t wyk[] = { 0, 'K', 'o', 'n', 's', 0 };                      /* Latin-1, NUL at its end */
    static const uint8_t album[] = { 3, 'A', 'l', 'b', 'u', 'm', ' ', 0xc5, 0x82 }; /* UTF-8: "Album ł" */
    static const uint8_t nr[] = { 0, '5', '/', '1', '0' }, rok[] = { 0, '1', '9', '9', '9' };
    static const uint8_t wa[] = { 0, 'W', 'A' };
    uint8_t b[512] = "ID3\x03";
    size_t n = 10;
    struct k1_muz_opis o;
    n += ramka23(b + n, "TIT2", tytul, sizeof tytul);
    n += ramka23(b + n, "TPE2", wa, sizeof wa);
    n += ramka23(b + n, "TPE1", wyk, sizeof wyk);
    n += ramka23(b + n, "TALB", album, sizeof album);
    n += ramka23(b + n, "TRCK", nr, sizeof nr);
    n += ramka23(b + n, "TYER", rok, sizeof rok);
    b[9] = (uint8_t)(n - 10 + 20); /* 20 bytes of padding */
    memset(&o, 0, sizeof o);
    EXPECT(muz_id3v2(b, sizeof b, &o) == n + 20);
    EXPECT(strcmp(o.tytul, "Zż") == 0 && strcmp(o.wykonawca, "Kons") == 0 && strcmp(o.album, "Album ł") == 0);
    EXPECT(o.nr == 5 && o.rok == 1999);
    memset(&o, 0, sizeof o); /* cut in the middle of a frame: what came before it, no more, no less */
    EXPECT(muz_id3v2(b, 30, &o) == 30 && strcmp(o.tytul, "Zż") == 0 && o.wykonawca[0] == '\0');
    b[3] = 5; /* no such version */
    EXPECT(muz_id3v2(b, sizeof b, &o) == 0);
    b[3] = 3, b[9] = 0x80; /* not synchsafe */
    EXPECT(muz_id3v2(b, sizeof b, &o) == 0);
}

static void id3v1(void)
{
    uint8_t b[200];
    struct k1_muz_opis o;
    memset(b, 0, sizeof b);
    memcpy(b + 72, "TAG", 3);
    memcpy(b + 75, "Stary tytu\xb3", 11); /* Latin-1, not UTF-8: as such */
    memcpy(b + 105, "Kons", 4);
    memcpy(b + 165, "1987", 4);
    b[72 + 126] = 7; /* ID3v1.1: the track */
    memset(&o, 0, sizeof o);
    strcpy(o.tytul, "Z ID3v2"); /* filled already: stays */
    muz_id3v1(b, sizeof b, &o);
    EXPECT(strcmp(o.tytul, "Z ID3v2") == 0 && strcmp(o.wykonawca, "Kons") == 0 && o.rok == 1987 && o.nr == 7);
    memset(&o, 0, sizeof o);
    muz_id3v1(b, sizeof b, &o);
    EXPECT(strcmp(o.tytul, "Stary tytu³") == 0);
    muz_id3v1(b, 100, &o); /* fewer than 128 bytes */
}

static size_t wpis(uint8_t *b, const char *t)
{
    uint32_t n = (uint32_t)strlen(t);
    b[0] = (uint8_t)n, b[1] = (uint8_t)(n >> 8), b[2] = (uint8_t)(n >> 16), b[3] = (uint8_t)(n >> 24);
    memcpy(b + 4, t, n);
    return 4 + n;
}

static void vorbis(void)
{
    static const char *const wpisy[] = { "title=Mała", "ALBUMARTIST=Kons", "Album=Pierwszy", "TRACKNUMBER=02",
                                         "DATE=2026-12-06", "COMMENT=nic", "TITLE=Drugi tytuł" };
    uint8_t b[512];
    size_t n = wpis(b, "K1 test");
    struct k1_muz_opis o;
    b[n] = 7, b[n + 1] = b[n + 2] = b[n + 3] = 0;
    n += 4;
    for (int i = 0; i < 7; i++)
        n += wpis(b + n, wpisy[i]);
    memset(&o, 0, sizeof o);
    muz_vorbis_komentarz(b, n, &o);
    EXPECT(strcmp(o.tytul, "Mała") == 0 && strcmp(o.album, "Pierwszy") == 0 && o.nr == 2 && o.rok == 2026);
    EXPECT(strcmp(o.wykonawca, "Kons") == 0); /* no ARTIST: the album's performer */
    memset(&o, 0, sizeof o);
    muz_vorbis_komentarz(b, n - 3, &o); /* the last cut off */
    EXPECT(strcmp(o.tytul, "Mała") == 0);
    b[0] = 0xff; /* the vendor longer than all */
    memset(&o, 0, sizeof o);
    muz_vorbis_komentarz(b, n, &o);
    EXPECT(o.tytul[0] == '\0');
}

void tagi(void)
{
    id3v2();
    id3v1();
    vorbis();
}
