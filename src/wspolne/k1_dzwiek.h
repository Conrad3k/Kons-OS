/* K1 — sound (0.12.0 step 1, ADR 0054): the formats shared by the sound service (src/dzwiek), nadzorca, its clients (gui;
 * from step 3 the VMM of a zone) and the test program.
 *
 * The sound service (usługa "dzwiek") is the only process with the sound card: nadzorca opens the card's playback node and
 * its controls and hands them over (DZWIEK_KARTA). A client never sees the card: it gets a channel to the service from
 * nadzorca (DZWIEK_KLIENT to the service, DZWIEK_KANAL to the client) and plays ONE stream through it — a ring of samples in
 * a memfd it gives once (DZWIEK_OTWORZ; exactly K1_DZW_PIERSCIEN_BAJTY, sealed: no shrinking, no growing), and after every
 * write the number of new frames (DZWIEK_ZAPISANO). The service never takes an index or a position from the client: it
 * counts the frames itself (struct k1_dzw_pierscien) and refuses more than the ring holds. It COPIES the frames out of the
 * ring before it mixes them (the client may change the ring at any time: then it only plays other noise). Samples are just
 * numbers: never in a log. 48 kHz, two channels interleaved, native order; since 0.12.3 (ADR 0055) a ring carries one of
 * the formats of K1_DZW_FORMATY (DZWIEK_OTWORZ a) and the service computes in floats (k1_dzw_tor.h). */
#ifndef K1_DZWIEK_H
#define K1_DZWIEK_H

#include <stddef.h>
#include <stdint.h>

#include "k1_korektor.h"
#include "k1_przestrzen.h"

#define K1_DZW_CZESTOTLIWOSC 48000
#define K1_DZW_KANALY 2
#define K1_DZW_RAMKA_BAJTY 4                /* one frame of S16: left and right, int16 each */
#define K1_DZW_RAMKA_MAKS 8                 /* the largest frame of K1_DZW_FORMATY (F32) */
#define K1_DZW_PIERSCIEN 16384u             /* frames in a client's ring (0.34 s), in every format */
#define K1_DZW_PIERSCIEN_BAJTY (K1_DZW_PIERSCIEN * K1_DZW_RAMKA_BAJTY) /* a ring of S16 */
#define K1_DZW_OKRES 1024u                  /* the service mixes and writes the card by periods (21 ms) */
#define K1_DZW_OKRESY 4u                    /* periods in the card's buffer (85 ms ahead at most) */
#define K1_DZW_GLOSNOSC_MAKS 100            /* the volume 0..100 % */
#define K1_DZW_GLOSNOSC_START 50            /* until a steering client says otherwise (gui: the remembered one, D5) */
#define K1_DZW_KROK 5                       /* step 2: one press of a volume key (%) */
#define K1_DZW_KARTA_NR_MAKS 31             /* the kernel's card and device numbers (SNDRV_CARDS = 32) */
#define K1_DZW_CISZA_S 5                    /* after this many seconds without a stream the card stops (T8) */
/* 0.13.0 (the owner's report, ADR 0055 point 21): the equalizer and Kons Spatial Audio keep the loudness of the sound
 * (its mean power over the octaves, as of music) instead of bounding every point by 100 % — the peaks they lift go at most
 * this much above it (+6 dB), and the limiter at the end of the path takes them. */
#define K1_DZW_ZAPAS 2.0

/* Who may be a client of the sound service — one table (rule 5; step 3 adds the zones).
 * X(NAME, number 1.., name in the log, 1: may steer — set the volume and the mute of all K1, may hear the microphone —
 * K1_DZW_SLUCHA_*: 0.13.5, ADR 0065). */
#define K1_DZW_KLIENCI(X)                                                                                     \
    X(GUI, 1, "pulpit", 1, NIE)            /* the popover "Dźwięk": the volume, the mute, "Odtwórz próbę"; 0.13.5:    \
                                            * the microphone's sign and its mute — never its sound */              \
    X(TEST, 2, "program testowy", 1, PROBKI) /* the test image only (TEST_DZWIEK) */                            \
    X(USTAWIENIA, 3, "Ustawienia", 1, POZIOM) /* step 2: Ustawienia → Dźwięk (DZWIEK_KANAL on its fd 4); 0.13.5:  \
                                               * "Powiedz coś" — the level only, never a sample */               \
    X(STREFA, 4, "strefa", 0, PROBKI)      /* step 3: a zone's VMM, for its guest (virtio-snd; DZWIEK_KANAL on fd 7); \
                                            * 0.13.5 step 2: hears only when nadzorca says so (DZWIEK_KLIENT d) */ \
    X(MUZYKA, 5, "Muzyka", 0, NIE)         /* 0.17.5 (ADR 0084): the tracks it plays, F32 (DZWIEK_KANAL on its fd 6) */
/* 0.13.5: what a client may hear of the microphone — nothing, the level (a bar that moves), the samples (its ring) */
enum { K1_DZW_SLUCHA_NIE = 0, K1_DZW_SLUCHA_POZIOM = 1, K1_DZW_SLUCHA_PROBKI = 2 };
#define K1_X_DZW_KLIENT(n, nr, ...) K1_DZW_KLIENT_##n = nr,
enum k1_dzw_klient { K1_DZW_KLIENCI(K1_X_DZW_KLIENT) };
#define K1_X_DZW_LICZ(...) +1
enum { K1_DZW_KLIENCI_MAKS = 0 K1_DZW_KLIENCI(K1_X_DZW_LICZ) }; /* numbered 1..MAKS (checked in k1_dzwiek.c) */
const char *k1_dzw_klient_nazwa(int nr); /* NULL outside 1..MAKS */
int k1_dzw_klient_steruje(int nr);        /* 1: may steer (0 outside 1..MAKS) */
int k1_dzw_klient_slucha(int nr);         /* K1_DZW_SLUCHA_* (NIE outside 1..MAKS) */

/* The formats of a client's ring (0.12.3 step 1, ADR 0055; rule 5: a new one is a row) — DZWIEK_OTWORZ a.
 * X(NAME, number, bytes of a frame, name in the log). */
#define K1_DZW_FORMATY(X)                                                                                   \
    X(S16, 0, 4, "16 bitów")        /* gui, Ustawienia, the test program: integers, as in 0.12.0 */        \
    X(F32, 1, 8, "zmiennoprzecinkowy") /* a zone's VMM: floats, ±1.0 the full scale (the guest's S16, S32, FLOAT) */
#define K1_X_DZW_FORMAT(n, nr, ...) K1_DZW_FORMAT_##n = nr,
enum k1_dzw_format { K1_DZW_FORMATY(K1_X_DZW_FORMAT) };
#define K1_DZW_FORMAT_MAKS 1
uint32_t k1_dzw_ramka_bajty(int format);   /* bytes of one frame; 0 outside 0..MAKS */
const char *k1_dzw_format_nazwa(int format); /* NULL outside 0..MAKS */
size_t k1_dzw_pierscien_bajty(int format); /* K1_DZW_PIERSCIEN frames of it; 0 outside */

/* DZWIEK_KARTA a: which node of the card comes with it (0.13.5: its recording node, the microphone) */
enum { K1_DZW_WEZEL_ODTWARZANIE = 1, K1_DZW_WEZEL_KONTROLKI = 2, K1_DZW_WEZEL_NAGRYWANIE = 3 };
#define K1_DZW_WEZEL_MAKS 3
/* DZWIEK_OTWORZ b, DZWIEK_ZAMKNIJ b (0.13.5): the stream a client plays, or the one it hears (the microphone) */
enum { K1_DZW_KIER_GRA = 0, K1_DZW_KIER_SLUCHA = 1 };
/* DZWIEK_MIKROFON a (0.13.5 step 1, ADR 0065): what the client asks — see k1_komunikat.h */
enum { K1_DZW_MIK_USTAW = 1, K1_DZW_MIK_POZIOM = 2, K1_DZW_MIK_WSTRZYMAJ = 3, K1_DZW_MIK_SESJA = 4, K1_DZW_MIK_TESTOWY = 5 };
#define K1_DZW_MIK_MAKS 5
/* DZWIEK_SESJA e (step 2): the session hears the microphone now; its microphone is muted (a click on its sign) */
#define K1_DZW_SES_SLUCHA 1
#define K1_DZW_SES_MIK_WYCISZONY 2
/* The microphone as the steering clients see it (DZWIEK_STAN e, k1_dzw_mik_pole): where it is, its level and mute, held
 * (gui's security screen on top: every listener gets silence), K1 hears it (Ustawienia's "Powiedz coś", the test
 * program; the sessions — DZWIEK_SESJA e). The source: none (no recording node), built in, in the headphones' jack (the
 * kernel switches to it itself — the HDA parser's auto-mic; the service only reads the jack). */
enum { K1_DZW_ZRODLO_BRAK = 0, K1_DZW_ZRODLO_WBUDOWANY = 1, K1_DZW_ZRODLO_SLUCHAWKI = 2 };
#define K1_DZW_ZRODLO_MAKS 2
#define K1_DZW_MIK_START 50 /* the level until gui gives the remembered one: 0 dB (k1_mik_wzmocnienie) */
struct k1_dzw_mik {
    int zrodlo, poziom, wyciszony, wstrzymany, slucha_k1;
};
/* Into DZWIEK_STAN e: bits 0–1 the source, 2–8 the level 0..100, 9 muted, 10 held, 11 K1 hears it; the rest 0. Inline:
 * the checking of messages (k1_kom_dzwiek.c, in every program) uses it. */
static inline int32_t k1_dzw_mik_pole(const struct k1_dzw_mik *m)
{
    return (int32_t)((uint32_t)m->zrodlo | (uint32_t)m->poziom << 2 | (uint32_t)(m->wyciszony != 0) << 9 |
                     (uint32_t)(m->wstrzymany != 0) << 10 | (uint32_t)(m->slucha_k1 != 0) << 11);
}
/* 0, or -1 (a bit or a value out of its range; m unchanged) */
static inline int k1_dzw_mik_z_pola(int32_t pole, struct k1_dzw_mik *m)
{
    uint32_t p = (uint32_t)pole;
    struct k1_dzw_mik w = { (int)(p & 3u), (int)(p >> 2 & 127u), (int)(p >> 9 & 1u), (int)(p >> 10 & 1u),
                            (int)(p >> 11 & 1u) };
    if (p >> 12 != 0 || w.zrodlo > K1_DZW_ZRODLO_MAKS || w.poziom > K1_DZW_GLOSNOSC_MAKS)
        return -1;
    *m = w;
    return 0;
}
const char *k1_dzw_zrodlo_nazwa(int zrodlo); /* "Wbudowany", "W słuchawkach"; "" for BRAK */
/* DZWIEK_STAN a: the card as the service sees it */
enum {
    K1_DZW_KARTA_SZUKA = 0, /* nadzorca has not said yet (the kernel finds the card a moment after start) */
    K1_DZW_KARTA_BRAK = 1,  /* the computer has no sound card K1 can use */
    K1_DZW_KARTA_JEST = 2,
    K1_DZW_KARTA_BLAD = 3,  /* it is there, but refused our format or a write: no sound */
};
#define K1_DZW_KARTA_MAKS 3
/* DZWIEK_STAN d: where the sound goes — the headphones when the card says something is in their jack (step 2; the kernel
 * mutes the speakers by itself). Each output has a volume and a mute of its own (D5). DZWIEK_GLOSNOSC c: of which (BRAK:
 * the one playing now). */
enum { K1_DZW_WYJSCIE_BRAK = 0, K1_DZW_WYJSCIE_GLOSNIKI = 1, K1_DZW_WYJSCIE_SLUCHAWKI = 2 };
#define K1_DZW_WYJSCIE_MAKS 2
/* 0.12.3 step 4 (the owner's D6: A — one "Własna"): DZWIEK_SCENA and its STAN with a = an output + this are that output's
 * "Własna" — the places of the last scene moved by hand, kept by the service for its steering clients (gui remembers it,
 * Ustawienia brings it back), never played; b = 1 there is one, 0 none yet. */
#define K1_DZW_SCENA_WLASNA 16
const char *k1_dzw_wyjscie_nazwa(int wyjscie); /* "Głośniki", "Słuchawki"; "" for BRAK */
/* Step 3 (D6: A): a session plays while its stream was given frames in the last K1_DZW_GRA_S seconds (silence a page
 * writes counts too — as a browser's tab "plays"); each session has a volume (0..100, start 100) and a mute of its own,
 * on top of the volume of K1. DZWIEK_SESJA tells the steering clients; DZWIEK_GLOSNOSC d = the zone sets them. */
#define K1_DZW_GRA_S 1.0
#define K1_DZW_SESJA_START 100

/* DZWIEK_ZAMKNIJ a */
enum { K1_DZW_PO_ODEGRANIU = 0, K1_DZW_OD_RAZU = 1 };

/* The service's count of a client's ring: frames written (the client's word) and taken (its own), modulo 2^32. */
struct k1_dzw_pierscien {
    uint32_t zapisane, pobrane;
};
/* The client wrote `ramki` more: 0, or -1 when that is more than the ring holds now (the client broke the rules). */
int k1_dzw_zapisano(struct k1_dzw_pierscien *p, uint32_t ramki);
/* Frames waiting to be taken (0..K1_DZW_PIERSCIEN). */
uint32_t k1_dzw_czeka(const struct k1_dzw_pierscien *p);
/* Copies up to `ile` waiting frames of `ramka` bytes each out of the ring `pamiec` (K1_DZW_PIERSCIEN frames) into `cel`
 * and counts them taken; returns how many. The copy wraps at the ring's end. */
uint32_t k1_dzw_pobierz(struct k1_dzw_pierscien *p, const uint8_t *pamiec, uint32_t ramka, uint8_t *cel, uint32_t ile);

/* Mixing, the volume, the limiter and the card's samples: k1_dzw_tor.h (0.12.3 step 1). */

/* The sample "Odtwórz próbę" (D3: A — K1's only sound): two soft notes, 660 Hz then 880 Hz, K1_DZW_PROBA_RAMKI frames,
 * made in the program (no sound file). Writes frames od..od+ile-1 of it into `cel`; returns how many (0: past its end). */
#define K1_DZW_PROBA_NUTA 16800u /* frames of one note (0.35 s) */
#define K1_DZW_PROBA_RAMKI (2u * K1_DZW_PROBA_NUTA)
#define K1_DZW_PROBA_SZCZYT 11000 /* its loudest sample at 100 % (a third of the most) */
uint32_t k1_dzw_proba(int16_t *cel, uint32_t od, uint32_t ile);

/* Step 2: a key of the volume (Linux KEY_VOLUMEUP, KEY_VOLUMEDOWN, KEY_MUTE; b of KLAWISZ: 1 down, 2 repeat) on the volume
 * and mute of the output playing now. Up: K1_DZW_KROK louder and unmuted; down: quieter (muted stays muted); mute: on/off
 * (only on a press, not a repeat). Returns 1 when it was such a key (the values may be unchanged: at the end of the scale). */
int k1_dzw_klawisz(unsigned kod, int wartosc, int *glosnosc, int *wyciszone);

/* Step 2: a headphone jack among the card's controls (the HDA parser's names, sound/hda/codecs/generic.c and
 * hda_jack.c: "Headphone Jack", "Front Headphone Jack", "Headphone Jack Phantom"…): 1 for such a name. Never a
 * microphone's ("Headset Mic Jack", "Mic Jack"). */
int k1_dzw_gniazdo_sluchawek(const char *nazwa);
/* 0.13.5: a jack of an outside microphone (the headset's): "Mic Jack", "Headset Mic Jack", "Front Mic Jack"… — one
 * the kernel can detect (never "… Phantom Jack": a built-in microphone, "Internal Mic Phantom Jack"). */
int k1_dzw_gniazdo_mikrofonu(const char *nazwa);

/* D5: the volume and the mute of each output, remembered by gui in skarbiec (its object K1_OB_GLOSNOSC):
 * "K1G1", then for the speakers and the headphones: the volume 0..100, muted 0/1. 0.12.3 step 2: "K1G2" — the same and
 * then the equalizer's ten bands of the speakers and of the headphones (half-decibels, two's complement, ±K1_KOR_MAKS).
 * Step 3: "K1G3" — the same and then the scene of Kons Spatial Audio of the speakers and of the headphones, 13 bytes each:
 * on 0/1, the four directions, the four widths (in steps of K1_PRZ_KROK) and the four distances — as in a message
 * (k1_prz_z_pol checks them). Step 4: "K1G4" — the same and then the "Własna" of the speakers and of the headphones, 13
 * bytes each in the same way (on = there is one). 0.13.5: "K1G5" — the same and then the microphone's level 0..100 and
 * its mute 0/1. Records "K1G1" … "K1G4" are still read (the equalizer flat, the scenes as at the start, no "Własna", the
 * microphone at K1_DZW_MIK_START, not muted). */
#define K1_DZW_ZAPIS_G1_BAJTY 8
#define K1_DZW_ZAPIS_G2_BAJTY (8 + 2 * K1_KOR_PASMA_N)
#define K1_DZW_ZAPIS_SCENA 13
#define K1_DZW_ZAPIS_G3_BAJTY (K1_DZW_ZAPIS_G2_BAJTY + 2 * K1_DZW_ZAPIS_SCENA)
#define K1_DZW_ZAPIS_G4_BAJTY (K1_DZW_ZAPIS_G3_BAJTY + 2 * K1_DZW_ZAPIS_SCENA)
#define K1_DZW_ZAPIS_BAJTY (K1_DZW_ZAPIS_G4_BAJTY + 2)
struct k1_dzw_zapamietane {
    int glosnosc[K1_DZW_WYJSCIE_MAKS + 1], wyciszone[K1_DZW_WYJSCIE_MAKS + 1]; /* by output; [BRAK] unused */
    int8_t korektor[K1_DZW_WYJSCIE_MAKS + 1][K1_KOR_PASMA_N];                    /* 0.12.3 step 2 */
    struct k1_prz_scena scena[K1_DZW_WYJSCIE_MAKS + 1];                         /* 0.12.3 step 3 */
    struct k1_prz_scena wlasna[K1_DZW_WYJSCIE_MAKS + 1];                        /* step 4 (wlaczona: there is one) */
    int mik_poziom, mik_wyciszony;                                              /* 0.13.5 */
};
void k1_dzw_zapamietane_domyslne(struct k1_dzw_zapamietane *z);
size_t k1_dzw_zapamietane_zapisz(const struct k1_dzw_zapamietane *z, uint8_t *buf); /* K1_DZW_ZAPIS_BAJTY */
int k1_dzw_zapamietane_czytaj(const uint8_t *buf, size_t n, struct k1_dzw_zapamietane *z); /* 0, or -1 (z unchanged);
                                                                                            * K1G1 … K1G5 */

#endif
