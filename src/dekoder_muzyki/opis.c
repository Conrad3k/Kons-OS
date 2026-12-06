/* K1 dekoder muzyki — the description of a music file from its headers (0.17.5, ADR 0084): FLAC (STREAMINFO, the Vorbis
 * comment), WAV (fmt, data, LIST INFO, an ID3v2 chunk), MP3 (ID3v2, the first frame, a Xing/Info or VBRI header, ID3v1
 * when the whole file is there), Ogg Vorbis (the identification and the comment packets, the last page's position when
 * the whole file is there). Pure; every length checked against what is there (OPIS: only the first piece of the file). */
#include <stdlib.h>
#include <string.h>

#include "dekoder_muzyki.h"
#include "k1_bajty.h"
#include "k1_dokument.h"

static uint32_t ms_z(uint64_t ramki, uint32_t czestotliwosc)
{
    uint64_t ms = czestotliwosc == 0 ? 0 : ramki * 1000 / czestotliwosc;
    return ms <= K1_MUZ_DLUGOSC_MAKS_MS ? (uint32_t)ms : 0;
}

static void dzwiek(struct k1_muz_opis *o, uint32_t kanaly, uint32_t czestotliwosc)
{
    o->kanaly = kanaly >= 1 && kanaly <= K1_MUZ_KANALY_MAKS ? (int)kanaly : 0;
    o->czestotliwosc = czestotliwosc >= K1_MUZ_CZEST_MIN && czestotliwosc <= K1_MUZ_CZEST_MAKS ? czestotliwosc : 0;
}

/* --- FLAC --- */

static int flac(const uint8_t *p, size_t n, struct k1_muz_opis *o)
{
    size_t i = 4;
    if (n < 4 || memcmp(p, "fLaC", 4) != 0)
        return K1_MUZ_BLAD_FORMAT;
    while (i + 4 <= n) {
        int ostatni = p[i] & 0x80, typ = p[i] & 0x7f;
        size_t dl = (size_t)p[i + 1] << 16 | (size_t)p[i + 2] << 8 | p[i + 3];
        const uint8_t *b = p + i + 4;
        if (dl > n - i - 4)
            break; /* cut off: what follows is not here */
        if (typ == 0 && dl >= 18) { /* STREAMINFO */
            uint32_t czest = (uint32_t)b[10] << 12 | (uint32_t)b[11] << 4 | b[12] >> 4;
            uint32_t bity = ((uint32_t)(b[12] & 1) << 4 | b[13] >> 4) + 1;
            uint64_t probki = (uint64_t)(b[13] & 0x0f) << 32 | k1_c32be(b + 14);
            dzwiek(o, ((b[12] >> 1) & 7) + 1u, czest);
            o->bity = bity >= 8 && bity <= 32 ? (int)bity : 0;
            o->ms = ms_z(probki, o->czestotliwosc);
        } else if (typ == 4) {
            muz_vorbis_komentarz(b, dl, o);
        }
        if (ostatni)
            break;
        i += 4 + dl;
    }
    return 0;
}

/* --- WAV --- */

static void wav_fmt(const uint8_t *b, size_t dl, struct k1_muz_opis *o, uint32_t *ramka)
{
    uint16_t format = k1_c16(b), bity = k1_c16(b + 14);
    if (dl < 16)
        return;
    if (format == 0xfffe && dl >= 26) { /* WAVE_FORMAT_EXTENSIBLE: the real format in its sub-format, its valid bits */
        format = k1_c16(b + 24);
        if (k1_c16(b + 18) != 0)
            bity = k1_c16(b + 18);
    }
    dzwiek(o, k1_c16(b + 2), k1_c32(b + 4));
    *ramka = k1_c16(b + 12);
    /* lossless: integers (PCM) of 8..32 bits, or floats (32 bits) — anything else (ADPCM, A-law, µ-law) is not */
    o->bity = (format == 1 && bity >= 8 && bity <= 32) || (format == 3 && bity == 32) ? bity : 0;
}

static int wav(const uint8_t *p, size_t n, uint64_t calosc, struct k1_muz_opis *o)
{
    size_t i = 12;
    uint32_t ramka = 0;
    if (n < 12 || memcmp(p, "RIFF", 4) != 0 || memcmp(p + 8, "WAVE", 4) != 0)
        return K1_MUZ_BLAD_FORMAT;
    while (i + 8 <= n) {
        size_t dl = k1_c32(p + i + 4), jest = dl < n - i - 8 ? dl : n - i - 8;
        const uint8_t *b = p + i + 8;
        if (memcmp(p + i, "fmt ", 4) == 0) {
            wav_fmt(b, jest, o, &ramka);
        } else if (memcmp(p + i, "data", 4) == 0) {
            uint64_t dane = calosc - (i + 8) < dl ? calosc - (i + 8) : dl; /* a stream's WAV: its size 0 or too large */
            if (dane == 0)
                dane = calosc - (i + 8);
            if (ramka != 0)
                o->ms = ms_z(dane / ramka, o->czestotliwosc);
        } else if (memcmp(p + i, "LIST", 4) == 0 && jest >= 4 && memcmp(b, "INFO", 4) == 0) {
            muz_riff_info(b + 4, jest - 4, o);
        } else if (memcmp(p + i, "id3 ", 4) == 0 || memcmp(p + i, "ID3 ", 4) == 0) {
            muz_id3v2(b, jest, o);
        }
        if (dl > n - i - 8)
            break;
        i += 8 + dl + (dl & 1);
    }
    return 0;
}

/* --- MP3 --- */

static const uint16_t KBPS[2][15] = {
    { 0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320 }, /* MPEG-1, layer III */
    { 0, 8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160 },     /* MPEG-2 and 2.5, layer III */
};
static const uint32_t HZ[3] = { 44100, 48000, 32000 };

/* A frame header of layer III at `r` (4 bytes): its kbps, rate, version (3 MPEG-1, 2 MPEG-2, 0 MPEG-2.5), mono. */
static int ramka_mp3(const uint8_t *r, uint32_t *kbps, uint32_t *hz, int *wersja, int *mono)
{
    int w = r[1] >> 3 & 3, b = r[2] >> 4, c = r[2] >> 2 & 3;
    if (r[0] != 0xff || (r[1] & 0xe0) != 0xe0 || w == 1 || (r[1] >> 1 & 3) != 1 || b == 0 || b == 15 || c == 3)
        return 0;
    *kbps = KBPS[w == 3 ? 0 : 1][b];
    *hz = HZ[c] >> (w == 3 ? 0 : w == 2 ? 1 : 2);
    *wersja = w;
    *mono = (r[3] >> 6) == 3;
    return 1;
}

static int mp3(const uint8_t *p, size_t n, uint64_t calosc, struct k1_muz_opis *o)
{
    size_t start = muz_id3v2(p, n, o), i = start, koniec = n < start + 65536 ? n : start + 65536;
    uint32_t kbps = 0, hz = 0;
    int wersja = 0, mono = 0;
    while (i + 4 <= koniec && !ramka_mp3(p + i, &kbps, &hz, &wersja, &mono))
        i++; /* some files have rubbish between the tag and the first frame */
    if (i + 4 > koniec)
        return start > 0 ? 0 : K1_MUZ_BLAD_FORMAT; /* a tag whose frames are beyond the first piece: the tag will do */
    dzwiek(o, mono ? 1 : 2, hz);
    {
        size_t x = i + 4 + (wersja == 3 ? (mono ? 17 : 32) : (mono ? 9 : 17)), v = i + 4 + 32;
        uint32_t na_ramke = wersja == 3 ? 1152 : 576;
        if (x + 12 <= n && (memcmp(p + x, "Xing", 4) == 0 || memcmp(p + x, "Info", 4) == 0) && (k1_c32be(p + x + 4) & 1))
            o->ms = ms_z((uint64_t)k1_c32be(p + x + 8) * na_ramke, hz);
        else if (v + 18 <= n && memcmp(p + v, "VBRI", 4) == 0)
            o->ms = ms_z((uint64_t)k1_c32be(p + v + 14) * na_ramke, hz);
        else if (kbps != 0) /* a constant bit rate: the size says it */
            o->ms = (calosc - i) * 8 / kbps <= K1_MUZ_DLUGOSC_MAKS_MS ? (uint32_t)((calosc - i) * 8 / kbps) : 0;
    }
    if (n == calosc)
        muz_id3v1(p, n, o);
    return 0;
}

/* --- Ogg Vorbis --- */

/* The packets of the first logical stream, one after another: the first two (identification, comment) into `pakiety`
 * (lengths in `dl`; each malloc'd, freed by the caller). 0, or -1 (no Ogg page at the start). */
static int pakiety_ogg(const uint8_t *p, size_t n, uint8_t *pakiety[2], size_t dl[2])
{
    size_t i = 0, ile = 0;
    uint32_t seria = 0;
    int pierwsza = 1;
    while (ile < 2 && i + 27 <= n && memcmp(p + i, "OggS", 4) == 0 && p[i + 4] == 0) {
        size_t segmenty = p[i + 26], dane = i + 27 + segmenty;
        if (dane > n)
            break;
        if (pierwsza)
            seria = k1_c32(p + i + 14), pierwsza = 0;
        for (size_t s = 0; s < segmenty && ile < 2 && k1_c32(p + i + 14) == seria; s++) {
            size_t z = p[i + 27 + s];
            uint8_t *nowy;
            if (z > n - dane)
                return 0;
            nowy = realloc(pakiety[ile], dl[ile] + z + 1);
            if (nowy == NULL)
                return 0;
            pakiety[ile] = nowy;
            memcpy(nowy + dl[ile], p + dane, z);
            dl[ile] += z;
            dane += z;
            if (z < 255)
                ile++;
        }
        i = dane;
    }
    return pierwsza ? -1 : 0;
}

/* The position of the last page of the stream (the whole file): the frames of the track; 0 when not found. */
static uint64_t ostatnia_pozycja(const uint8_t *p, size_t n)
{
    for (size_t i = n >= 27 ? n - 27 : 0; i > 0 && n - i < (1u << 20); i--)
        if (memcmp(p + i, "OggS", 4) == 0 && p[i + 4] == 0 && (p[i + 5] & 4))
            return k1_c64(p + i + 6) >> 63 ? 0 : k1_c64(p + i + 6);
    return 0;
}

static int vorbis(const uint8_t *p, size_t n, uint64_t calosc, struct k1_muz_opis *o)
{
    uint8_t *pak[2] = { NULL, NULL };
    size_t dl[2] = { 0, 0 };
    int r = K1_MUZ_BLAD_FORMAT;
    if (pakiety_ogg(p, n, pak, dl) == 0 && dl[0] >= 30 && memcmp(pak[0], "\x01vorbis", 7) == 0) {
        int32_t nominalna = (int32_t)k1_c32(pak[0] + 20);
        dzwiek(o, pak[0][11], k1_c32(pak[0] + 12));
        if (n == calosc)
            o->ms = ms_z(ostatnia_pozycja(p, n), o->czestotliwosc);
        else if (nominalna > 0) /* only the start of the file: from its bit rate */
            o->ms = calosc * 8000 / (uint64_t)nominalna <= K1_MUZ_DLUGOSC_MAKS_MS
                        ? (uint32_t)(calosc * 8000 / (uint64_t)nominalna) : 0;
        if (dl[1] > 7 && memcmp(pak[1], "\x03vorbis", 7) == 0)
            muz_vorbis_komentarz(pak[1] + 7, dl[1] - 7, o);
        r = 0;
    }
    free(pak[0]);
    free(pak[1]);
    return r;
}

int muz_opis_pliku(const uint8_t *p, size_t n, uint64_t calosc, int typ, struct k1_muz_opis *o)
{
    int r;
    memset(o, 0, sizeof *o);
    if (p == NULL || n > calosc)
        return K1_MUZ_BLAD_FORMAT;
    o->typ = typ;
    switch (typ) {
    case K1_TYP_FLAC: r = flac(p, n, o); break;
    case K1_TYP_WAV: r = wav(p, n, calosc, o); break;
    case K1_TYP_MP3: r = mp3(p, n, calosc, o); break;
    case K1_TYP_VORBIS: r = vorbis(p, n, calosc, o); break;
    default: r = K1_MUZ_BLAD_FORMAT;
    }
    if (r != 0)
        memset(o, 0, sizeof *o);
    return r;
}
