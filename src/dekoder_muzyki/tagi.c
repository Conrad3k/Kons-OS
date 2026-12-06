/* K1 dekoder muzyki — the tags of a music file (0.17.5, ADR 0084): ID3v2 (2.2, 2.3, 2.4) and ID3v1 (MP3, also an ID3v2
 * inside WAV), Vorbis comments (FLAC, Ogg Vorbis), RIFF INFO (WAV). Pure: every length checked against what is there,
 * the texts made safe by k1_muz_tekst (valid UTF-8, no control characters). A field already set is never overwritten:
 * the first tag that has it wins (ID3v2 before ID3v1). */
#include <stdlib.h>
#include <string.h>

#include "dekoder_muzyki.h"
#include "k1_bajty.h"
#include "k1_dokument.h"

enum { POLE_TYTUL, POLE_WYKONAWCA, POLE_ALBUM, POLE_NR, POLE_ROK, POLE_WYKONAWCA_ALBUMU, POLA };

int muz_liczba(const char *t)
{
    int v = 0, i = 0;
    while (t[i] >= '0' && t[i] <= '9' && i < 4)
        v = v * 10 + (t[i++] - '0');
    return i > 0 && (t[i] < '0' || t[i] > '9') && v >= 1 ? v : 0;
}

int muz_rok(const char *t)
{
    int v = 0;
    for (int i = 0; i < 4; i++) {
        if (t[i] < '0' || t[i] > '9')
            return 0;
        v = v * 10 + (t[i] - '0');
    }
    return v >= 1 && (t[4] < '0' || t[4] > '9') ? v : 0;
}

/* A text of 8-bit characters whose encoding the tag does not say: UTF-8 when it is valid UTF-8, else Latin-1. */
static int kod_8bit(const uint8_t *s, size_t n)
{
    for (size_t i = 0; i < n && s[i] != 0;) {
        uint32_t k;
        size_t d = k1_dok_utf8(s + i, n - i, &k);
        if (d == 0)
            return K1_MUZ_KOD_LATIN1;
        i += d;
    }
    return K1_MUZ_KOD_UTF8;
}

/* Field `pole` of `o` from `s` (n bytes in `kod`), when it is still empty. */
static void ustaw(struct k1_muz_opis *o, char wyk_albumu[K1_MUZ_TEKST], int pole, const uint8_t *s, size_t n, int kod)
{
    char t[K1_MUZ_TEKST];
    char *cel = pole == POLE_TYTUL ? o->tytul : pole == POLE_WYKONAWCA ? o->wykonawca : pole == POLE_ALBUM ? o->album
              : pole == POLE_WYKONAWCA_ALBUMU ? wyk_albumu : NULL;
    if (k1_muz_tekst(s, n, kod, t) == 0)
        return;
    if (cel != NULL) {
        if (cel[0] == '\0')
            memcpy(cel, t, K1_MUZ_TEKST);
    } else if (pole == POLE_NR && o->nr == 0) {
        o->nr = muz_liczba(t);
    } else if (pole == POLE_ROK && o->rok == 0) {
        o->rok = muz_rok(t);
    }
}

static void wykonawca_albumu(struct k1_muz_opis *o, const char wyk_albumu[K1_MUZ_TEKST])
{
    if (o->wykonawca[0] == '\0')
        memcpy(o->wykonawca, wyk_albumu, K1_MUZ_TEKST);
}

/* --- ID3v2 --- */

static const struct ramka_id3 {
    char id[5], id22[4];
    int pole;
} RAMKI_ID3[] = {
    { "TIT2", "TT2", POLE_TYTUL }, { "TPE1", "TP1", POLE_WYKONAWCA }, { "TPE2", "TP2", POLE_WYKONAWCA_ALBUMU },
    { "TALB", "TAL", POLE_ALBUM }, { "TRCK", "TRK", POLE_NR }, { "TYER", "TYE", POLE_ROK }, { "TDRC", "", POLE_ROK },
};

static uint32_t synchsafe(const uint8_t *p)
{
    return (uint32_t)(p[0] & 0x7f) << 21 | (uint32_t)(p[1] & 0x7f) << 14 | (uint32_t)(p[2] & 0x7f) << 7 | (p[3] & 0x7f);
}

/* Unsynchronisation undone in place (each 0xff 0x00 becomes 0xff): the new length. */
static size_t odsynchronizuj(uint8_t *p, size_t n)
{
    size_t j = 0;
    for (size_t i = 0; i < n; i++) {
        p[j++] = p[i];
        if (p[i] == 0xff && i + 1 < n && p[i + 1] == 0x00)
            i++;
    }
    return j;
}

/* A text frame of ID3v2 (`d`, n bytes: the encoding, then the text) into its field. */
static void ramka_tekstowa(struct k1_muz_opis *o, char *wa, int pole, const uint8_t *d, size_t n)
{
    int kod;
    if (n < 2)
        return;
    switch (d[0]) {
    case 0: kod = kod_8bit(d + 1, n - 1); break;
    case 1: /* UTF-16 with a byte order mark */
        if (n >= 3 && d[1] == 0xfe && d[2] == 0xff)
            kod = K1_MUZ_KOD_UTF16BE;
        else
            kod = K1_MUZ_KOD_UTF16LE;
        break;
    case 2: kod = K1_MUZ_KOD_UTF16BE; break;
    case 3: kod = K1_MUZ_KOD_UTF8; break;
    default: return;
    }
    ustaw(o, wa, pole, d + 1, n - 1, kod);
}

/* The frames of a tag of version `wer` (2..4) in `b` (n bytes, after the header and the extended header). */
static void ramki_id3(struct k1_muz_opis *o, char *wa, int wer, int bez_synch, uint8_t *b, size_t n)
{
    size_t naglowek = wer == 2 ? 6 : 10, i = 0;
    while (i + naglowek <= n && b[i] != 0) {
        uint8_t *r = b + i;
        size_t dl = wer == 2 ? (size_t)r[3] << 16 | (size_t)r[4] << 8 | r[5] : wer == 3 ? k1_c32be(r + 4) : synchsafe(r + 4);
        uint8_t fl = wer == 2 ? 0 : r[9];
        uint8_t *d = r + naglowek;
        if (dl > n - i - naglowek)
            return; /* cut off (OPIS: the start of the file only) or damaged: the frames after it are lost too */
        i += naglowek + dl;
        if ((wer == 3 && (fl & 0xc0) != 0) || (wer == 4 && (fl & 0x0c) != 0))
            continue; /* compressed or encrypted: not for us */
        if ((wer == 3 && (fl & 0x20) != 0) || (wer == 4 && (fl & 0x40) != 0)) {
            if (dl < 1)
                continue;
            d++, dl--; /* the group byte */
        }
        if (wer == 4 && (fl & 0x01) != 0) {
            if (dl < 4)
                continue;
            d += 4, dl -= 4; /* the length before unsynchronisation */
        }
        if (wer == 4 && (bez_synch || (fl & 0x02) != 0))
            dl = odsynchronizuj(d, dl);
        for (size_t k = 0; k < sizeof RAMKI_ID3 / sizeof RAMKI_ID3[0]; k++)
            if (wer == 2 ? RAMKI_ID3[k].id22[0] != 0 && memcmp(r, RAMKI_ID3[k].id22, 3) == 0
                         : memcmp(r, RAMKI_ID3[k].id, 4) == 0)
                ramka_tekstowa(o, wa, RAMKI_ID3[k].pole, d, dl);
    }
}

size_t muz_id3v2(const uint8_t *p, size_t n, struct k1_muz_opis *o)
{
    char wa[K1_MUZ_TEKST] = "";
    size_t dl, mam, poczatek = 10;
    uint8_t *b;
    int wer, fl;
    if (n < 10 || memcmp(p, "ID3", 3) != 0 || p[3] < 2 || p[3] > 4 || p[4] == 0xff ||
        (p[6] | p[7] | p[8] | p[9]) >= 0x80)
        return 0;
    wer = p[3], fl = p[5];
    dl = 10 + (size_t)synchsafe(p + 6) + (wer == 4 && (fl & 0x10) ? 10 : 0);
    mam = (dl < n ? dl : n) - 10;
    if ((wer == 2 && (fl & 0x40)) || mam == 0)
        return dl < n ? dl : n; /* 2.2 compressed: no scheme was ever defined for it */
    b = malloc(mam);
    if (b == NULL)
        return dl < n ? dl : n;
    memcpy(b, p + 10, mam);
    if (wer < 4 && (fl & 0x80))
        mam = odsynchronizuj(b, mam);
    poczatek = 0;
    if (wer >= 3 && (fl & 0x40) && mam >= 4) { /* the extended header: skipped */
        size_t r = wer == 3 ? 4 + (size_t)k1_c32be(b) : synchsafe(b);
        poczatek = r <= mam ? r : mam;
    }
    ramki_id3(o, wa, wer, wer == 4 && (fl & 0x80), b + poczatek, mam - poczatek);
    free(b);
    wykonawca_albumu(o, wa);
    return dl < n ? dl : n;
}

/* --- ID3v1 --- */

void muz_id3v1(const uint8_t *p, size_t n, struct k1_muz_opis *o)
{
    const uint8_t *t;
    char wa[K1_MUZ_TEKST] = "";
    if (n < 128 || memcmp(p + n - 128, "TAG", 3) != 0)
        return;
    t = p + n - 128;
    ustaw(o, wa, POLE_TYTUL, t + 3, 30, kod_8bit(t + 3, 30));
    ustaw(o, wa, POLE_WYKONAWCA, t + 33, 30, kod_8bit(t + 33, 30));
    ustaw(o, wa, POLE_ALBUM, t + 63, 30, kod_8bit(t + 63, 30));
    ustaw(o, wa, POLE_ROK, t + 93, 4, K1_MUZ_KOD_LATIN1);
    if (t[125] == 0 && t[126] != 0 && o->nr == 0) /* ID3v1.1: the track in the last byte of the comment */
        o->nr = t[126];
}

/* --- Vorbis comments --- */

static const struct pole_tekstowe {
    const char *klucz;
    int pole;
} KLUCZE_VORBIS[] = {
    { "TITLE", POLE_TYTUL }, { "ARTIST", POLE_WYKONAWCA }, { "ALBUMARTIST", POLE_WYKONAWCA_ALBUMU },
    { "ALBUM ARTIST", POLE_WYKONAWCA_ALBUMU }, { "ALBUM", POLE_ALBUM }, { "TRACKNUMBER", POLE_NR }, { "DATE", POLE_ROK },
    { "YEAR", POLE_ROK },
};

/* 1 when `s` (n bytes) starts with `klucz` and '=' (the key in any case, ASCII); its value then from *wartosc. */
static int klucz_vorbis(const uint8_t *s, size_t n, const char *klucz, size_t *wartosc)
{
    size_t k = strlen(klucz);
    if (n <= k || s[k] != '=')
        return 0;
    for (size_t i = 0; i < k; i++) {
        uint8_t c = s[i] >= 'a' && s[i] <= 'z' ? (uint8_t)(s[i] - 32) : s[i];
        if (c != (uint8_t)klucz[i])
            return 0;
    }
    *wartosc = k + 1;
    return 1;
}

void muz_vorbis_komentarz(const uint8_t *p, size_t n, struct k1_muz_opis *o)
{
    char wa[K1_MUZ_TEKST] = "";
    size_t i, ile;
    if (n < 8 || k1_c32(p) > n - 8)
        return;
    i = 4 + (size_t)k1_c32(p); /* the vendor's text: not shown */
    ile = k1_c32(p + i);
    i += 4;
    for (size_t c = 0; c < ile && i + 4 <= n; c++) {
        size_t dl = k1_c32(p + i), w;
        i += 4;
        if (dl > n - i)
            break;
        for (size_t k = 0; k < sizeof KLUCZE_VORBIS / sizeof KLUCZE_VORBIS[0]; k++)
            if (klucz_vorbis(p + i, dl, KLUCZE_VORBIS[k].klucz, &w)) {
                ustaw(o, wa, KLUCZE_VORBIS[k].pole, p + i + w, dl - w, K1_MUZ_KOD_UTF8);
                break;
            }
        i += dl;
    }
    wykonawca_albumu(o, wa);
}

/* --- RIFF INFO --- */

static const struct pole_riff {
    char id[5];
    int pole;
} POLA_RIFF[] = {
    { "INAM", POLE_TYTUL }, { "IART", POLE_WYKONAWCA }, { "IPRD", POLE_ALBUM }, { "ITRK", POLE_NR },
    { "IPRT", POLE_NR },    { "ICRD", POLE_ROK },
};

void muz_riff_info(const uint8_t *p, size_t n, struct k1_muz_opis *o)
{
    char wa[K1_MUZ_TEKST] = "";
    size_t i = 0;
    while (i + 8 <= n) {
        size_t dl = k1_c32(p + i + 4);
        if (dl > n - i - 8)
            dl = n - i - 8;
        for (size_t k = 0; k < sizeof POLA_RIFF / sizeof POLA_RIFF[0]; k++)
            if (memcmp(p + i, POLA_RIFF[k].id, 4) == 0)
                ustaw(o, wa, POLA_RIFF[k].pole, p + i + 8, dl, kod_8bit(p + i + 8, dl));
        i += 8 + dl + (dl & 1);
    }
}
