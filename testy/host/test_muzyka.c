/* K1 — host test of music (0.17.5, ADR 0084): the description record (k1_muzyka.c), the tags and headers of the music
 * decoder (src/dekoder_muzyki: tagi.c, opis.c), its decoders and parts (biblioteki.c, graj.c) and the change of rate
 * (przelicz.c), under ASan/UBSan. Files: testy/host/korpus-muzyka (made once with ffmpeg: a 1 kHz tone at 1/8 of the
 * full scale, −3 dB in each channel — ffmpeg's mono to stereo: 0.0884 — with tags — MP3 44.1 kHz, Ogg Vorbis 48 kHz, FLAC 24 bits / 96 kHz) and WAV files this test writes itself
 * (16 and 24 bits, float). The sound is checked as sound: the length to the frame, the level of the tone, nothing above
 * 24 kHz left after 96 → 48 kHz, nothing lost below 20 kHz, 48 kHz bit for bit. Usage: test_muzyka KATALOG */
#define K1_TEST_GLOWNY
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "dekoder_muzyki.h"
#include "k1_dokument.h"
#include "k1_test_host.h"
#include "test_muzyka.h"

static const char *katalog;

uint8_t *wczytaj(const char *nazwa, size_t *n)
{
    char sciezka[512];
    uint8_t *d;
    long dl;
    FILE *f;
    snprintf(sciezka, sizeof sciezka, "%s/%s", katalog, nazwa);
    f = fopen(sciezka, "rb");
    if (f == NULL || fseek(f, 0, SEEK_END) != 0 || (dl = ftell(f)) < 0 || fseek(f, 0, SEEK_SET) != 0) {
        fprintf(stderr, "brak %s\n", sciezka);
        exit(2);
    }
    d = malloc((size_t)dl + 1);
    if (d == NULL || fread(d, 1, (size_t)dl, f) != (size_t)dl)
        exit(2);
    fclose(f);
    *n = (size_t)dl;
    return d;
}

static void z16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8);
}

static void z32(uint8_t *p, uint32_t v)
{
    z16(p, v), z16(p + 2, v >> 16);
}

size_t wav(uint8_t *b, int bity, int zmienne, uint32_t czest, uint32_t ramki, double hz, double a)
{
    static const char info[] = "LIST\x20\0\0\0INFOINAM\x05\0\0\0Fala\0\0IART\x05\0\0\0Kons\0\0";
    uint32_t bajty = (uint32_t)bity / 8;
    size_t i = 44 + sizeof info - 1;
    memcpy(b, "RIFF\0\0\0\0WAVEfmt \x10\0\0\0", 20);
    z16(b + 20, zmienne ? 3 : 1), z16(b + 22, 2), z32(b + 24, czest), z32(b + 28, czest * 2 * bajty);
    z16(b + 32, 2 * bajty), z16(b + 34, (uint32_t)bity);
    memcpy(b + 36, info, sizeof info - 1);
    memcpy(b + 36 + sizeof info - 1, "data", 4);
    z32(b + 40 + sizeof info - 1, ramki * 2 * bajty);
    for (uint32_t r = 0; r < ramki; r++)
        for (int k = 0; k < 2; k++, i += bajty) {
            double s = a * sin(2 * M_PI * hz * r / czest);
            if (zmienne) {
                float f = (float)s;
                memcpy(b + i, &f, 4);
            } else {
                int32_t v = (int32_t)lrint(s * (bity == 16 ? 32767.0 : 8388607.0));
                for (uint32_t j = 0; j < bajty; j++)
                    b[i + j] = (uint8_t)((uint32_t)v >> (8 * j));
            }
        }
    z32(b + 4, (uint32_t)i - 8);
    return i;
}

/* ---- the description record and its texts ---- */

static void rekord(void)
{
    struct k1_muz_opis o = { K1_TYP_FLAC, 2, 3, 2026, 24, 215000, 96000, "Zażółć gęślą jaźń", "Kons", "K1" }, w;
    uint8_t b[K1_MUZ_OPIS_REKORD], z[K1_MUZ_OPIS_REKORD];
    k1_muz_opis_zapisz(&o, b);
    EXPECT(k1_muz_opis_czytaj(b, sizeof b, &w) == 0 && memcmp(&o, &w, sizeof o) == 0);
    EXPECT(k1_muz_opis_czytaj(b, sizeof b - 1, &w) == -1);
    memcpy(z, b, sizeof z), z[0] = 'X';
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1 && w.typ == 0);
    memcpy(z, b, sizeof z), z[11] = 1; /* reserved */
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    memcpy(z, b, sizeof z), z[24 + 100] = 'x'; /* after the title's NUL */
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    memcpy(z, b, sizeof z), z[24] = 0xff; /* not UTF-8 */
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    memcpy(z, b, sizeof z), z[152] = '\n'; /* a control character */
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    memset(z, 0, sizeof z), memcpy(z, b, 24), memset(z + 24, 'x', K1_MUZ_TEKST); /* no NUL */
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    o.typ = K1_TYP_MP3; /* bits only for lossless files */
    k1_muz_opis_zapisz(&o, z);
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    o.typ = K1_TYP_PNG, o.bity = 0;
    k1_muz_opis_zapisz(&o, z);
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
    o.typ = K1_TYP_WAV, o.czestotliwosc = K1_MUZ_CZEST_MAKS + 1;
    k1_muz_opis_zapisz(&o, z);
    EXPECT(k1_muz_opis_czytaj(z, sizeof z, &w) == -1);
}

static void teksty(void)
{
    char t[K1_MUZ_TEKST], dlugi[400];
    static const uint8_t latin1[] = { 'Z', 'a', 0xbf, 0xf3, 'w' };
    static const uint8_t u16le[] = { 0x5a, 0, 0x7c, 0x01, 0x42, 0x01, 0x77, 0 };   /* "Zżłw" */
    static const uint8_t u16be[] = { 0, 0x5a, 0x01, 0x7c, 0x01, 0x42, 0, 0x77 };
    static const uint8_t brud[] = { ' ', 'a', '\t', '\t', 'b', 0x01, 'c', ' ', ' ' };
    EXPECT(k1_muz_tekst((const uint8_t *)"Kons K1", 7, K1_MUZ_KOD_UTF8, t) == 7 && strcmp(t, "Kons K1") == 0);
    EXPECT(k1_muz_tekst(latin1, sizeof latin1, K1_MUZ_KOD_LATIN1, t) > 0 && strcmp(t, "Za¿ów") == 0);
    EXPECT(k1_muz_tekst(u16le, sizeof u16le, K1_MUZ_KOD_UTF16LE, t) > 0 && strcmp(t, "Zżłw") == 0);
    EXPECT(k1_muz_tekst(u16be, sizeof u16be, K1_MUZ_KOD_UTF16BE, t) > 0 && strcmp(t, "Zżłw") == 0);
    EXPECT(k1_muz_tekst(brud, sizeof brud, K1_MUZ_KOD_UTF8, t) > 0 && strcmp(t, "a b c") == 0);
    EXPECT(k1_muz_tekst((const uint8_t *)"\xff\xfe", 2, K1_MUZ_KOD_UTF8, t) == 0 && t[0] == '\0');
    for (size_t i = 0; i + 2 <= sizeof dlugi; i += 2)
        memcpy(dlugi + i, "ż", 2);
    EXPECT(k1_muz_tekst((const uint8_t *)dlugi, sizeof dlugi, K1_MUZ_KOD_UTF8, t) == 126 && strlen(t) == 126);
    EXPECT(muz_liczba("07/12") == 7 && muz_liczba("x") == 0 && muz_liczba("10000") == 0);
    EXPECT(muz_rok("2019-05-01") == 2019 && muz_rok("19") == 0);
}

static void jakosc(void)
{
    struct k1_muz_opis o = { .typ = K1_TYP_FLAC, .bity = 16, .czestotliwosc = 44100 };
    char t[64];
    EXPECT(k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_LOSSLESS && strcmp(k1_muz_jakosc_nazwa(1), "Lossless") == 0);
    o.bity = 24, o.czestotliwosc = 48000;
    EXPECT(k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_LOSSLESS); /* 24 bits at 48 kHz: Lossless, as in Apple Music */
    o.czestotliwosc = 96000;
    EXPECT(k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_HIRES && strcmp(k1_muz_jakosc_nazwa(2), "Hi-Res Lossless") == 0);
    o.bity = 16;
    EXPECT(k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_LOSSLESS);
    o.bity = 8;
    EXPECT(k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_BRAK && k1_muz_jakosc_nazwa(0) == NULL);
    o = (struct k1_muz_opis){ .typ = K1_TYP_MP3, .czestotliwosc = 96000 };
    EXPECT(k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_BRAK); /* lossy: never a badge */
    k1_muz_czas(187000, t, sizeof t);
    EXPECT(strcmp(t, "3:07") == 0);
    k1_muz_czas(3735000, t, sizeof t);
    EXPECT(strcmp(t, "1:02:15") == 0);
    k1_muz_czas(0, t, sizeof t);
    EXPECT(strcmp(t, "–") == 0);
}

/* ---- the files ---- */

static void opis_pliku(const char *nazwa, int typ, struct k1_muz_opis *o)
{
    size_t n;
    uint8_t *p = wczytaj(nazwa, &n);
    EXPECT(k1_dok_typ(p, n, n) == typ);
    EXPECT(muz_opis_pliku(p, n, n, typ, o) == 0);
    free(p);
}

static void opisy(void)
{
    struct k1_muz_opis o;
    uint8_t *b = malloc(1 << 20);
    size_t n;
    opis_pliku("proba.mp3", K1_TYP_MP3, &o);
    EXPECT(strcmp(o.tytul, "Próba MP3") == 0 && strcmp(o.wykonawca, "Zespół K1") == 0);
    EXPECT(strcmp(o.album, "Album testowy") == 0 && o.nr == 3 && o.rok == 2024);
    EXPECT(o.czestotliwosc == 44100 && o.kanaly == 2 && o.bity == 0 && o.ms >= 1000 && o.ms <= 1100);
    opis_pliku("proba.ogg", K1_TYP_VORBIS, &o);
    EXPECT(strcmp(o.tytul, "Próba Ogg") == 0 && strcmp(o.wykonawca, "Zespół K1") == 0 && o.nr == 4 && o.rok == 2025);
    EXPECT(o.czestotliwosc == 48000 && o.bity == 0 && o.ms >= 990 && o.ms <= 1010);
    opis_pliku("proba.flac", K1_TYP_FLAC, &o);
    EXPECT(strcmp(o.tytul, "Próba FLAC") == 0 && strcmp(o.album, "Album testowy") == 0 && o.nr == 1 && o.rok == 2026);
    EXPECT(o.czestotliwosc == 96000 && o.bity == 24 && o.ms == 250 && k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_HIRES);
    n = wav(b, 24, 0, 96000, 48000, 1000, 0.5);
    EXPECT(k1_dok_typ(b, n, n) == K1_TYP_WAV && muz_opis_pliku(b, n, n, K1_TYP_WAV, &o) == 0);
    EXPECT(o.bity == 24 && o.czestotliwosc == 96000 && o.ms == 500 && strcmp(o.tytul, "Fala") == 0);
    EXPECT(strcmp(o.wykonawca, "Kons") == 0 && k1_muz_jakosc(&o) == K1_MUZ_JAKOSC_HIRES);
    n = wav(b, 32, 1, 48000, 4800, 1000, 0.5);
    EXPECT(muz_opis_pliku(b, n, n, K1_TYP_WAV, &o) == 0 && o.bity == 32 && o.ms == 100);
    EXPECT(muz_opis_pliku(b, n, n, K1_TYP_FLAC, &o) == K1_MUZ_BLAD_FORMAT); /* not its headers */
    EXPECT(muz_opis_pliku(b, 10, n, K1_TYP_WAV, &o) != 0 || o.ms == 0);     /* cut off: no length from nothing */
    free(b);
}

/* ---- the samples ---- */

#define TON 0.0884f /* the tone of the corpus in each channel */

static float *zebrane;
static size_t n_zebranych, czesci;
static int ostatnia_byla;

static int zbierz(int fd, uint32_t ramki, uint32_t nr, int ostatnia)
{
    size_t b = (size_t)ramki * K1_MUZ_RAMKA;
    EXPECT(nr == czesci && !ostatnia_byla && ramki >= 1 && ramki <= K1_MUZ_CZESC_RAMEK);
    zebrane = realloc(zebrane, (n_zebranych + ramki) * K1_MUZ_RAMKA);
    EXPECT(zebrane != NULL && pread(fd, zebrane + n_zebranych * 2, b, 0) == (ssize_t)b);
    n_zebranych += ramki;
    czesci++;
    ostatnia_byla = ostatnia;
    return 0;
}

/* Decodes `p`: the frames at 48 kHz; *szczyt — the largest sample in the middle (away from the filter's start) */
static size_t zdekoduj(const uint8_t *p, size_t n, int typ, float *szczyt)
{
    n_zebranych = czesci = 0;
    ostatnia_byla = 0;
    EXPECT(muz_graj(p, n, typ, zbierz) == 0 && ostatnia_byla);
    *szczyt = 0;
    for (size_t i = n_zebranych / 4 * 2; i < n_zebranych / 4 * 6; i++)
        *szczyt = fabsf(zebrane[i]) > *szczyt ? fabsf(zebrane[i]) : *szczyt;
    return n_zebranych;
}

static void dekodowanie(void)
{
    uint8_t *b = malloc(4 << 20), *p;
    float s;
    size_t n;
    p = wczytaj("proba.flac", &n); /* 0.25 s of 96 kHz: exactly 12000 frames at 48 kHz */
    EXPECT(zdekoduj(p, n, K1_TYP_FLAC, &s) == 12000 && fabsf(s - TON) < 0.0005f);
    free(p);
    p = wczytaj("proba.ogg", &n);
    EXPECT(zdekoduj(p, n, K1_TYP_VORBIS, &s) == 48000 && fabsf(s - TON) < 0.01f);
    free(p);
    p = wczytaj("proba.mp3", &n); /* the encoder's delay taken away (its LAME header): a second */
    EXPECT(zdekoduj(p, n, K1_TYP_MP3, &s) >= 48000 && n_zebranych <= 50200 && fabsf(s - TON) < 0.01f);
    free(p);
    n = wav(b, 16, 0, 44100, 44100 * 3, 1000, 0.5); /* 3 s: the first part 2 s, the rest in the second */
    EXPECT(zdekoduj(b, n, K1_TYP_WAV, &s) == 144000 && czesci == 2 && fabsf(s - 0.5f) < 0.001f);
    n = wav(b, 32, 1, 48000, 4800, 1000, 0.5); /* 48 kHz float: bit for bit */
    EXPECT(zdekoduj(b, n, K1_TYP_WAV, &s) == 4800 && memcmp(zebrane, b + n - 4800 * 8, 4800 * 8) == 0);
    n = wav(b, 32, 1, 48000, 4800, 1000, 1.5); /* above the full scale: held at it */
    EXPECT(zdekoduj(b, n, K1_TYP_WAV, &s) == 4800 && s == 1.0f);
    EXPECT(muz_graj(b, 60, K1_TYP_WAV, zbierz) != 0); /* cut off before its samples */
    EXPECT(muz_graj((const uint8_t *)"fLaC", 4, K1_TYP_FLAC, zbierz) == K1_MUZ_BLAD_FORMAT);
    free(b);
}

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "użycie: test_muzyka KATALOG\n");
        return 2;
    }
    katalog = argv[1];
    rekord();
    teksty();
    jakosc();
    opisy();
    dekodowanie();
    przeliczanie();
    tagi();
    free(zebrane);
    return K1_TEST_KONIEC("test_muzyka");
}
