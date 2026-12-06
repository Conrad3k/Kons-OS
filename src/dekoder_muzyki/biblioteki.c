/* K1 dekoder muzyki — the decoders of the formats (0.17.5, ADR 0084; docs/ZALEZNOSCI.md): dr_mp3, dr_flac, dr_wav (David
 * Reid) and stb_vorbis (Sean Barrett) — public domain, single files, unchanged in src/zewnetrzne/muzyka (SHA256SUMS),
 * built here and nowhere else: from memory only (no file functions: *_NO_STDIO), the allocator of musl. They read a
 * hostile file: the process is the boundary (a sandbox without paths, its memory and time limited; one file, then it
 * ends), not they. Each gives floats in the file's own channels; here they become two (one: twice; more: dr_* — the first
 * two, stb_vorbis — its own mix to two). */
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#define DR_FLAC_NO_OGG /* FLAC in Ogg: not a type of K1 (k1_dok_typ) */
#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "dr_flac.h"
#include "dr_mp3.h"
#include "dr_wav.h"
#include "stb_vorbis.c"

#include <stdlib.h>
#include <string.h>

#include "dekoder_muzyki.h"
#include "k1_dokument.h"

#define BUFOR 4096 /* frames read at once from a dr_* decoder */

struct dr {
    union {
        drmp3 mp3;
        drwav wav;
    } u;
    drflac *flac;
    float bufor[BUFOR * K1_MUZ_KANALY_MAKS];
};

static int otworz_dr(struct muz_zrodlo *z, struct dr *d, const uint8_t *p, size_t n)
{
    switch (z->typ) {
    case K1_TYP_MP3:
        if (!drmp3_init_memory(&d->u.mp3, p, n, NULL))
            return K1_MUZ_BLAD_FORMAT;
        z->kanaly = d->u.mp3.channels, z->czestotliwosc = d->u.mp3.sampleRate;
        return 0;
    case K1_TYP_FLAC:
        d->flac = drflac_open_memory(p, n, NULL);
        if (d->flac == NULL)
            return K1_MUZ_BLAD_FORMAT;
        z->kanaly = d->flac->channels, z->czestotliwosc = d->flac->sampleRate, z->bity = d->flac->bitsPerSample;
        z->ramki = d->flac->totalPCMFrameCount;
        return 0;
    case K1_TYP_WAV:
        if (!drwav_init_memory(&d->u.wav, p, n, NULL))
            return K1_MUZ_BLAD_FORMAT;
        z->kanaly = d->u.wav.channels, z->czestotliwosc = d->u.wav.sampleRate, z->bity = d->u.wav.bitsPerSample;
        z->ramki = d->u.wav.totalPCMFrameCount;
        return 0;
    default:
        return K1_MUZ_BLAD_FORMAT;
    }
}

int muz_zrodlo_otworz(struct muz_zrodlo *z, int typ, const uint8_t *p, size_t n)
{
    int r;
    memset(z, 0, sizeof *z);
    z->typ = typ;
    if (typ == K1_TYP_VORBIS) {
        int blad = 0;
        stb_vorbis *v = n <= (size_t)INT32_MAX ? stb_vorbis_open_memory(p, (int)n, &blad, NULL) : NULL;
        stb_vorbis_info i;
        if (v == NULL)
            return K1_MUZ_BLAD_FORMAT;
        i = stb_vorbis_get_info(v);
        z->kanaly = (uint32_t)i.channels, z->czestotliwosc = i.sample_rate, z->d = v;
    } else {
        struct dr *d = calloc(1, sizeof *d);
        if (d == NULL)
            return K1_MUZ_BLAD_PAMIEC;
        z->d = d;
        r = otworz_dr(z, d, p, n);
        if (r != 0) {
            free(d);
            z->d = NULL;
            return r;
        }
    }
    if (z->kanaly < 1 || (typ != K1_TYP_VORBIS && z->kanaly > K1_MUZ_KANALY_MAKS) || z->czestotliwosc < K1_MUZ_CZEST_MIN || z->czestotliwosc > K1_MUZ_CZEST_MAKS) {
        muz_zrodlo_zamknij(z);
        return K1_MUZ_BLAD_FORMAT;
    }
    return 0;
}

static size_t czytaj_dr(struct muz_zrodlo *z, struct dr *d, size_t ile)
{
    switch (z->typ) {
    case K1_TYP_MP3: return (size_t)drmp3_read_pcm_frames_f32(&d->u.mp3, ile, d->bufor);
    case K1_TYP_FLAC: return (size_t)drflac_read_pcm_frames_f32(d->flac, ile, d->bufor);
    default: return (size_t)drwav_read_pcm_frames_f32(&d->u.wav, ile, d->bufor);
    }
}

size_t muz_zrodlo_czytaj(struct muz_zrodlo *z, float *buf, size_t ile)
{
    struct dr *d = z->d;
    size_t mam, k = z->kanaly;
    if (z->typ == K1_TYP_VORBIS) {
        size_t n = ile < (size_t)INT32_MAX / 2 ? ile : (size_t)INT32_MAX / 2;
        int r = stb_vorbis_get_samples_float_interleaved(z->d, 2, buf, (int)(n * 2));
        return r > 0 ? (size_t)r : 0;
    }
    mam = czytaj_dr(z, d, ile < BUFOR ? ile : BUFOR);
    for (size_t i = 0; i < mam; i++) {
        buf[2 * i] = d->bufor[i * k];
        buf[2 * i + 1] = d->bufor[i * k + (k > 1 ? 1 : 0)];
    }
    return mam;
}

void muz_zrodlo_zamknij(struct muz_zrodlo *z)
{
    struct dr *d = z->d;
    if (d == NULL)
        return;
    if (z->typ == K1_TYP_VORBIS) {
        stb_vorbis_close(z->d);
    } else {
        if (z->typ == K1_TYP_MP3)
            drmp3_uninit(&d->u.mp3);
        else if (z->typ == K1_TYP_FLAC)
            drflac_close(d->flac);
        else
            drwav_uninit(&d->u.wav);
        free(d);
    }
    z->d = NULL;
}
