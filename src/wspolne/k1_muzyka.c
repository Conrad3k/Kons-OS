/* K1 — music (k1_muzyka.h): the description of a track and its texts. Pure functions: the music decoder writes them,
 * Muzyka checks them (host tests: testy/host/test_muzyka.c, fuzzing: fuzz_muzyka.c). */
#include "k1_muzyka.h"

#include <stdio.h>
#include <string.h>

#include "k1_bajty.h"
#include "k1_dokument.h"

static const uint8_t MAGIA[4] = { 'K', '1', 'M', '1' };

void k1_muz_opis_zapisz(const struct k1_muz_opis *o, uint8_t b[K1_MUZ_OPIS_REKORD])
{
    memset(b, 0, K1_MUZ_OPIS_REKORD);
    memcpy(b, MAGIA, 4);
    b[4] = (uint8_t)o->typ;
    b[5] = (uint8_t)o->kanaly;
    k1_z16(b + 6, (uint16_t)o->nr);
    k1_z16(b + 8, (uint16_t)o->rok);
    b[10] = (uint8_t)o->bity;
    k1_z32(b + 12, o->ms);
    k1_z32(b + 16, o->czestotliwosc);
    memcpy(b + 24, o->tytul, strnlen(o->tytul, K1_MUZ_TEKST - 1));
    memcpy(b + 24 + K1_MUZ_TEKST, o->wykonawca, strnlen(o->wykonawca, K1_MUZ_TEKST - 1));
    memcpy(b + 24 + 2 * K1_MUZ_TEKST, o->album, strnlen(o->album, K1_MUZ_TEKST - 1));
}

/* A character a text of the description may not have: control characters (C0, DEL, C1), the line and paragraph
 * separators, the marks that change the direction of the text, the byte order mark. */
static int zakazany(uint32_t k)
{
    return k < 0x20 || (k >= 0x7f && k <= 0x9f) || k == 0x2028 || k == 0x2029 || (k >= 0x200e && k <= 0x200f) ||
           (k >= 0x202a && k <= 0x202e) || (k >= 0x2066 && k <= 0x2069) || k == 0xfeff;
}

/* One text field of K1_MUZ_TEKST bytes: valid, then NUL to its end; copied into `out`. 0, or -1. */
static int tekst_pola(const uint8_t *p, char out[K1_MUZ_TEKST])
{
    size_t n = strnlen((const char *)p, K1_MUZ_TEKST), i = 0;
    if (n == K1_MUZ_TEKST)
        return -1;
    for (size_t j = n; j < K1_MUZ_TEKST; j++)
        if (p[j] != 0)
            return -1;
    while (i < n) {
        uint32_t k;
        size_t d = k1_dok_utf8(p + i, n - i, &k);
        if (d == 0 || zakazany(k))
            return -1;
        i += d;
    }
    memcpy(out, p, K1_MUZ_TEKST);
    return 0;
}

static int typ_muzyki(int t)
{
    return t >= 1 && t <= K1_TYPY_MAKS && k1_typ_rodzina(t) == K1_RODZINA_MUZYKA;
}

int k1_muz_opis_czytaj(const uint8_t *b, size_t n, struct k1_muz_opis *o)
{
    struct k1_muz_opis w;
    memset(o, 0, sizeof *o);
    memset(&w, 0, sizeof w);
    if (b == NULL || n != K1_MUZ_OPIS_REKORD || memcmp(b, MAGIA, 4) != 0 || b[11] != 0 || k1_c32(b + 20) != 0)
        return -1;
    w.typ = b[4];
    w.kanaly = b[5];
    w.nr = k1_c16(b + 6);
    w.rok = k1_c16(b + 8);
    w.bity = b[10];
    w.ms = k1_c32(b + 12);
    w.czestotliwosc = k1_c32(b + 16);
    if (!typ_muzyki(w.typ) || w.kanaly > K1_MUZ_KANALY_MAKS || w.nr > 9999 || w.rok > 9999 ||
        (w.bity != 0 && (w.bity < 8 || w.bity > 32 || k1_typ_rodzina(w.typ) != K1_RODZINA_MUZYKA ||
                         (w.typ != K1_TYP_FLAC && w.typ != K1_TYP_WAV))) ||
        w.ms > K1_MUZ_DLUGOSC_MAKS_MS ||
        (w.czestotliwosc != 0 && (w.czestotliwosc < K1_MUZ_CZEST_MIN || w.czestotliwosc > K1_MUZ_CZEST_MAKS)) ||
        tekst_pola(b + 24, w.tytul) != 0 || tekst_pola(b + 24 + K1_MUZ_TEKST, w.wykonawca) != 0 ||
        tekst_pola(b + 24 + 2 * K1_MUZ_TEKST, w.album) != 0)
        return -1;
    *o = w;
    return 0;
}

/* The next code point of `s` in `kodowanie` from *i (moved past it); 0xfffd for an invalid sequence. */
static uint32_t nastepny(const uint8_t *s, size_t n, size_t *i, int kodowanie)
{
    uint32_t k, d;
    size_t dl;
    switch (kodowanie) {
    case K1_MUZ_KOD_LATIN1:
        return s[(*i)++];
    case K1_MUZ_KOD_UTF16LE:
    case K1_MUZ_KOD_UTF16BE:
        if (n - *i < 2) {
            *i = n;
            return 0xfffd;
        }
        k = kodowanie == K1_MUZ_KOD_UTF16LE ? (uint32_t)(s[*i] | s[*i + 1] << 8) : (uint32_t)(s[*i] << 8 | s[*i + 1]);
        *i += 2;
        if (k < 0xd800 || k > 0xdfff)
            return k;
        if (k > 0xdbff || n - *i < 2)
            return 0xfffd;
        d = kodowanie == K1_MUZ_KOD_UTF16LE ? (uint32_t)(s[*i] | s[*i + 1] << 8) : (uint32_t)(s[*i] << 8 | s[*i + 1]);
        if (d < 0xdc00 || d > 0xdfff)
            return 0xfffd;
        *i += 2;
        return 0x10000 + ((k - 0xd800) << 10) + (d - 0xdc00);
    default:
        dl = k1_dok_utf8(s + *i, n - *i, &k);
        if (dl == 0) {
            (*i)++;
            return 0xfffd;
        }
        *i += dl;
        return k;
    }
}

static size_t do_utf8(uint32_t k, uint8_t *p)
{
    if (k < 0x80) {
        p[0] = (uint8_t)k;
        return 1;
    }
    if (k < 0x800) {
        p[0] = (uint8_t)(0xc0 | k >> 6);
        p[1] = (uint8_t)(0x80 | (k & 0x3f));
        return 2;
    }
    if (k < 0x10000) {
        p[0] = (uint8_t)(0xe0 | k >> 12);
        p[1] = (uint8_t)(0x80 | (k >> 6 & 0x3f));
        p[2] = (uint8_t)(0x80 | (k & 0x3f));
        return 3;
    }
    p[0] = (uint8_t)(0xf0 | k >> 18);
    p[1] = (uint8_t)(0x80 | (k >> 12 & 0x3f));
    p[2] = (uint8_t)(0x80 | (k >> 6 & 0x3f));
    p[3] = (uint8_t)(0x80 | (k & 0x3f));
    return 4;
}

size_t k1_muz_tekst(const uint8_t *s, size_t n, int kodowanie, char out[K1_MUZ_TEKST])
{
    size_t i = 0, dl = 0;
    int spacja = 0;
    memset(out, 0, K1_MUZ_TEKST);
    while (s != NULL && i < n) {
        uint32_t k = nastepny(s, n, &i, kodowanie);
        uint8_t u[4];
        size_t d;
        if (k == 0) /* a NUL ends the text (ID3 ends its texts so; Vorbis comments have none) */
            break;
        if (k == 0xfeff) /* a byte order mark inside: nothing */
            continue;
        if (zakazany(k) || k == ' ' || k == 0xfffd || (k >= 0xd800 && k <= 0xdfff) || k > 0x10ffff) {
            spacja = dl > 0;
            continue;
        }
        d = do_utf8(k, u);
        if (dl + (size_t)spacja + d > K1_MUZ_TEKST - 1)
            break; /* whole letters only */
        if (spacja)
            out[dl++] = ' ';
        spacja = 0;
        memcpy(out + dl, u, d);
        dl += d;
    }
    return dl;
}

static const struct {
    int nr, bity;
    uint32_t czest;
    const char *nazwa;
} JAKOSCI[] = {
#define K1_X_MUZ_JAKOSC_W(n, nr, nazwa, bity, czest) { nr, bity, czest, nazwa },
    K1_MUZ_JAKOSCI(K1_X_MUZ_JAKOSC_W)
};

int k1_muz_jakosc(const struct k1_muz_opis *o)
{
    for (size_t i = 0; i < sizeof JAKOSCI / sizeof JAKOSCI[0]; i++)
        if (o->bity >= JAKOSCI[i].bity && o->czestotliwosc >= JAKOSCI[i].czest)
            return JAKOSCI[i].nr;
    return K1_MUZ_JAKOSC_BRAK;
}

const char *k1_muz_jakosc_nazwa(int jakosc)
{
    for (size_t i = 0; i < sizeof JAKOSCI / sizeof JAKOSCI[0]; i++)
        if (JAKOSCI[i].nr == jakosc)
            return JAKOSCI[i].nazwa;
    return NULL;
}

void k1_muz_czas(uint32_t ms, char *t, size_t n)
{
    uint32_t s = (ms + 500) / 1000;
    if (ms == 0)
        snprintf(t, n, "–");
    else if (s >= 3600)
        snprintf(t, n, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
    else
        snprintf(t, n, "%u:%02u", s / 60, s % 60);
}
