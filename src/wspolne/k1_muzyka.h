/* K1 — music (0.17.5, ADR 0084): the limits and the formats shared by the music decoder (src/dekoder_muzyki), nadzorca,
 * Muzyka and the tests.
 *
 * The music decoder (usługa "dekoder muzyki") turns one music file (MP3, FLAC, WAV, Ogg Vorbis — the types of family
 * "muzyka" in K1_TYPY) into what Muzyka needs and ends (a new process for every file, as the picture decoder, ADR 0032).
 * Muzyka never reads a byte of a music file itself: it passes the pieces skarbiec gives it on to the decoder unread.
 * Two jobs (DEKM_UTWOR b):
 *   OPIS — from the start of a file (at most K1_MUZ_OPIS_BAJTY): its description only — the tags (title, performer,
 *          album, number, year) and what its headers say (the length when they say it); for the library
 *   GRAJ — the whole file: the description, then every sample: 48 kHz, two channels, float interleaved (±1.0 the full
 *          scale: the format F32 of the sound service's rings, k1_dzwiek.h — Muzyka copies them into its ring as they
 *          are). Not S16: the sound service plays 24 bits where the card can (the owner: the quality of sound comes
 *          first), so a file of 24 bits reaches the card whole; a file of 48 kHz — bit for bit
 * The description travels in a sealed memfd of K1_MUZ_OPIS_REKORD bytes (k1_muz_opis_zapisz / _czytaj — every field
 * checked by the receiver), the samples in a sealed memfd of exactly frames × K1_MUZ_RAMKA bytes. Tag texts come from a hostile
 * file: valid UTF-8 without control characters (the decoder repairs them, Muzyka checks them again), never in a log. */
#ifndef K1_MUZYKA_H
#define K1_MUZYKA_H

#include <stddef.h>
#include <stdint.h>

/* The limits — one table (measured: docs/komponenty/dekoder_muzyki.md). Memory, not safety, sets them: the file, the
 * samples it gives and the decoders' own work must fit in K1_MUZ_PAMIEC together; nadzorca makes the sandbox from the
 * same numbers (profile.c). Muzyka keeps the samples of the track it plays (the profile of Muzyka: K1_MUZ_PROBKI_BAJTY
 * more than an application). */
#define K1_MUZ_MAKS_BAJTY (256u << 20)    /* the file (FLAC of 20 min in 24 bits / 96 kHz: ~200 MB) */
#define K1_MUZ_MAKS_S 1200                /* the longest track Muzyka plays (20 min); longer: "Utwór jest za długi" */
#define K1_MUZ_CZESTOTLIWOSC 48000        /* the samples it gives (= K1_DZW_CZESTOTLIWOSC) */
#define K1_MUZ_RAMKA 8                    /* one frame given: left and right, float each (= K1_DZW_FORMAT_F32) */
#define K1_MUZ_MAKS_RAMEK ((uint32_t)K1_MUZ_MAKS_S * K1_MUZ_CZESTOTLIWOSC)
#define K1_MUZ_PROBKI_BAJTY ((uint64_t)K1_MUZ_MAKS_RAMEK * K1_MUZ_RAMKA) /* 460 MB */
#define K1_MUZ_OPIS_BAJTY (1u << 20)      /* OPIS: the start of a file it reads — the first piece skarbiec gives (= K1_DOK_KAWALEK;
                                           * the tags are at the start) */
#define K1_MUZ_PAMIEC (768u << 20)        /* the file + the samples + the work of the decoders */
#define K1_MUZ_ZAPAS (64u << 20)          /* code, stacks, the memfd it gives */
#define K1_MUZ_CZAS_CPU 300               /* s of processor time (20 min of 192 kHz: ~60 s on an X230 — the filter) */
#define K1_MUZ_DLUGOSC_MAKS_MS 86400000u  /* the longest length a header may say (OPIS: a day; longer is "unknown") */
/* GRAJ: the samples come in parts (DEKM_PROBKI), each its own sealed memfd — the first short (Muzyka plays at once),
 * the others longer; the decoder goes on while the track plays (it decodes far faster than it plays) */
#define K1_MUZ_CZESC_PIERWSZA (2u * K1_MUZ_CZESTOTLIWOSC) /* 2 s */
#define K1_MUZ_CZESC_RAMEK (30u * K1_MUZ_CZESTOTLIWOSC)   /* 30 s: 11.5 MB */
#define K1_MUZ_CZESCI_MAKS (K1_MUZ_MAKS_RAMEK / K1_MUZ_CZESC_RAMEK + 2)
#define K1_MUZ_KANALY_MAKS 8              /* channels in a file it plays (more than two: the first two) */
#define K1_MUZ_CZEST_MIN 8000             /* the sample rates of a file it plays */
#define K1_MUZ_CZEST_MAKS 384000

/* The jobs (DEKM_UTWOR b) */
enum { K1_MUZ_TRYB_OPIS = 1, K1_MUZ_TRYB_GRAJ = 2 };
#define K1_MUZ_TRYB_MAKS 2

/* Results of the decoder (DEKM_BLAD a) */
#define K1_MUZ_BLAD_FORMAT (-50)     /* not music K1 reads */
#define K1_MUZ_BLAD_USZKODZONY (-51) /* damaged or cut off */
#define K1_MUZ_BLAD_DLUGI (-52)      /* longer than K1_MUZ_MAKS_S */
#define K1_MUZ_BLAD_PAMIEC (-53)     /* it does not fit in the memory the decoder has */
#define K1_MUZ_BLAD_MIN (-53)

/* The description of a track. Texts: UTF-8, NUL-padded, "" when the file has none. */
#define K1_MUZ_TEKST 128 /* bytes with the NUL */
struct k1_muz_opis {
    int typ;                  /* K1_TYP_* of the file (family "muzyka") */
    int kanaly;               /* 0 unknown, 1..K1_MUZ_KANALY_MAKS */
    int nr, rok;              /* 0 unknown, 1..9999 */
    int bity;                 /* the bits of a sample of a lossless file (FLAC, WAV PCM: 8..32); 0 — lossy or unknown */
    uint32_t ms;              /* the length, 0 unknown (OPIS from a header; GRAJ: of the samples given) */
    uint32_t czestotliwosc;   /* 0 unknown, K1_MUZ_CZEST_MIN..K1_MUZ_CZEST_MAKS */
    char tytul[K1_MUZ_TEKST], wykonawca[K1_MUZ_TEKST], album[K1_MUZ_TEKST];
};
/* Bytes (little-endian): "K1M1" 0, typ 4, kanaly 5, nr 6 (u16), rok 8 (u16), bity 10, 0 11, ms 12 (u32), czestotliwosc
 * 16 (u32), 0 20 (u32), tytul 24, wykonawca 152, album 280. */
#define K1_MUZ_OPIS_REKORD 408
_Static_assert(24 + 3 * K1_MUZ_TEKST == K1_MUZ_OPIS_REKORD, "k1_muz_opis: layout");
void k1_muz_opis_zapisz(const struct k1_muz_opis *o, uint8_t b[K1_MUZ_OPIS_REKORD]);
/* Checks every field (the magic, ranges, zeros, each text: valid UTF-8, no control character, NUL-padded) — 0, or -1
 * with `o` zeroed. */
int k1_muz_opis_czytaj(const uint8_t *b, size_t n, struct k1_muz_opis *o);
/* A text from a file made a text of the description: `s` of `n` bytes in `kodowanie` (K1_MUZ_KOD_*) into `out`
 * (K1_MUZ_TEKST bytes): invalid sequences and control characters become a space, spaces at the ends and doubled ones
 * go, cut on whole letters; "" when nothing is left. Its length. */
enum { K1_MUZ_KOD_UTF8 = 0, K1_MUZ_KOD_LATIN1 = 1, K1_MUZ_KOD_UTF16LE = 2, K1_MUZ_KOD_UTF16BE = 3 };
size_t k1_muz_tekst(const uint8_t *s, size_t n, int kodowanie, char out[K1_MUZ_TEKST]);

/* The quality of a file, as Apple Music shows it (0.17.5, the owner's wish): a badge next to the track — of the file, not
 * of what K1 plays (48 kHz; 24 bits where the card can). X(NAME, number, the badge, the least bits, the least rate
 * in Hz). The first row a description reaches wins (from the top); none: no badge. Only lossless files have `bity`. */
#define K1_MUZ_JAKOSCI(X)                                       \
    X(HIRES, 2, "Hi-Res Lossless", 24, 48001)  /* 24 bits and more above 48 kHz (Apple: 88.2..192 kHz) */ \
    X(LOSSLESS, 1, "Lossless", 16, K1_MUZ_CZEST_MIN) /* CD and better: 16 bits and more */
#define K1_X_MUZ_JAKOSC(n, nr, ...) K1_MUZ_JAKOSC_##n = nr,
enum { K1_MUZ_JAKOSC_BRAK = 0, K1_MUZ_JAKOSCI(K1_X_MUZ_JAKOSC) };
int k1_muz_jakosc(const struct k1_muz_opis *o);   /* K1_MUZ_JAKOSC_* */
const char *k1_muz_jakosc_nazwa(int jakosc);       /* the badge; NULL for BRAK and outside */

/* "3:07", "1:02:15" — the length of `ms` milliseconds (0: "–") into `t` (at least 12 bytes). */
void k1_muz_czas(uint32_t ms, char *t, size_t n);

#endif
