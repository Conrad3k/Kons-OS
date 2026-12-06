/* K1 dekoder muzyki — the parts of the music decoder (0.17.5, ADR 0084). main.c: the channel and the job; opis.c: the
 * description from a file's headers; tagi.c: the tags (ID3v2, ID3v1, Vorbis comments, RIFF INFO); biblioteki.c: the
 * decoders (dr_mp3, dr_flac, dr_wav, stb_vorbis — src/zewnetrzne/muzyka); przelicz.c: any sample rate → 48 kHz float
 * stereo; graj.c: the whole file → the samples in a memfd. opis.c, tagi.c and przelicz.c are pure: host tests
 * (testy/host/test_muzyka.c) and fuzzing (fuzz_muzyka.c) build them. */
#ifndef K1_DEKODER_MUZYKI_H
#define K1_DEKODER_MUZYKI_H

#include <stddef.h>
#include <stdint.h>

#include "k1_muzyka.h"

/* --- opis.c --- */
/* The description of a music file of type `typ` (family "muzyka"; k1_dok_typ said so) from its first `n` bytes —
 * `calosc` is the size of the whole file (n ≤ calosc; OPIS: the first piece only). The length when the headers say it
 * (FLAC, WAV, MP3 with a Xing/VBRI header: exact; MP3 without: from the bit rate; Ogg Vorbis: from the nominal bit rate),
 * the tags. 0, or K1_MUZ_BLAD_FORMAT when its headers are not those of `typ`. */
int muz_opis_pliku(const uint8_t *p, size_t n, uint64_t calosc, int typ, struct k1_muz_opis *o);

/* --- tagi.c --- */
/* An ID3v2 tag at the start of `p`: its whole length (with the header and the footer) and its texts put into `o`
 * (only fields still empty); 0 when there is none. Never more than `n`. */
size_t muz_id3v2(const uint8_t *p, size_t n, struct k1_muz_opis *o);
/* An ID3v1 tag in the last 128 bytes of `p` (the whole file): its texts into the fields of `o` still empty. */
void muz_id3v1(const uint8_t *p, size_t n, struct k1_muz_opis *o);
/* A Vorbis comment (FLAC's VORBIS_COMMENT, the second packet of Ogg Vorbis without its 7 bytes "\x03vorbis"): the
 * fields TITLE, ARTIST (ALBUMARTIST when no ARTIST), ALBUM, TRACKNUMBER, DATE into `o` (only empty ones). */
void muz_vorbis_komentarz(const uint8_t *p, size_t n, struct k1_muz_opis *o);
/* The list INFO of a RIFF file (after "INFO"): INAM, IART, IPRD, ITRK/IPRT, ICRD into `o` (only empty ones). */
void muz_riff_info(const uint8_t *p, size_t n, struct k1_muz_opis *o);
/* A number at the start of a text ("7", "07/12"): 1..9999, or 0. A year: the first four digits ("2019-05-01"). */
int muz_liczba(const char *t);
int muz_rok(const char *t);

/* --- przelicz.c --- */
/* Samples of any rate (K1_MUZ_CZEST_MIN..K1_MUZ_CZEST_MAKS), two channels of float (±1.0 the full scale), made 48 kHz:
 * a polyphase windowed sinc (Kaiser, about −100 dB beyond the band; the exact ratio 48000/rate in lowest terms — every
 * phase computed, never an interpolated one). Floats out: no rounding, no dither (the sound service quantizes once, for
 * the card). 48 kHz: the samples as they are, bit for bit. */
struct muz_przelicz;
struct muz_przelicz *muz_przelicz_nowe(uint32_t czestotliwosc);
void muz_przelicz_koniec(struct muz_przelicz *p);
/* `ile` frames of `wej` in; what came out into `wyj` (room for `miejsce` frames, at least muz_przelicz_maks(p, ile)):
 * its frames. `ile` = 0: the end — what is still inside comes out (the frames the whole input makes, no more). */
size_t muz_przelicz(struct muz_przelicz *p, const float *wej, size_t ile, float *wyj, size_t miejsce);
size_t muz_przelicz_maks(const struct muz_przelicz *p, size_t ile);

/* --- biblioteki.c --- */
/* One decoder over a whole file in memory: its channels, rate, bits (0: not integers — MP3, Vorbis) and frames (0:
 * unknown before the end). */
struct muz_zrodlo {
    int typ;
    uint32_t kanaly, czestotliwosc, bity;
    uint64_t ramki;
    void *d;
};
int muz_zrodlo_otworz(struct muz_zrodlo *z, int typ, const uint8_t *p, size_t n); /* 0, or K1_MUZ_BLAD_* */
/* Up to `ile` frames into `buf` — two channels (one: twice; more: the first two), float; 0 at the end. */
size_t muz_zrodlo_czytaj(struct muz_zrodlo *z, float *buf, size_t ile);
void muz_zrodlo_zamknij(struct muz_zrodlo *z);

/* --- graj.c --- */
/* The whole file → its samples, part after part, each given to `wyslij` (a sealed memfd of `ramki` frames, part `nr`,
 * `ostatnia`; it closes nothing; 0, or -1: stop). 0, or K1_MUZ_BLAD_* (no part was the last). */
int muz_graj(const uint8_t *p, size_t n, int typ, int (*wyslij)(int fd, uint32_t ramki, uint32_t nr, int ostatnia));

#endif
