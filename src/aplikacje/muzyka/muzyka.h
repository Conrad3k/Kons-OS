/* K1 Muzyka — state shared by the modules (0.17.5, ADR 0084):
 *   main.c        the window: its parts, keys and the mouse
 *   lista.c       the library on the screen: albums and their tracks, scrolling, clicks
 *   odtwarzacz.c  the player at the bottom: the track, its quality badge, ⏮ ⏯ ⏭, the progress bar
 *   biblioteka.c  skarbiec (fd 4): the music Muzyka may see, the descriptions of its tracks; the file to open (fd 5)
 *   dekoder.c     the music decoder (fd 6 to nadzorca): pieces of a file to it, its description and samples back
 *   granie.c      playing: the samples in parts, Muzyka's ring to the sound service (F32), pause, seeking, the next one
 *   kolejnosc.c   the order of the library and the names shown (pure: testy/host/test_muzyka_aplikacja.c) */
#ifndef K1_MUZYKA_APL_H
#define K1_MUZYKA_APL_H

#include <stdint.h>

#include "k1_aplikacja.h"
#include "k1_dokument.h"
#include "k1_muzyka.h"

#define TAG "K1-MUZYKA"
#define FD_SKARBIEC 4
#define FD_PLIK 5       /* nadzorca: the file to open (PLIK_OTWORZ) */
#define FD_NADZORCA 6   /* nadzorca: a music decoder (MUZYKA_DEKODER → MUZYKA_KANAL), the channel to dzwiek */
#define KANAL_SKARBIEC 0 /* apl.kanaly[] */
#define KANAL_PLIK 1
#define KANAL_NADZORCA 2
#define KANAL_DEKODER 3
#define KANAL_DZWIEK 4

/* Layout (window coordinates) */
#define SZER 960
#define WYS 640
#define NAGLOWEK_Y K1_OKNO_TYTUL          /* "Biblioteka", the count, "Otwórz…" */
#define KOLUMNY_Y (NAGLOWEK_Y + 64)       /* the names of the columns */
#define LISTA_Y (KOLUMNY_Y + 28)          /* the list */
#define ODTW_H 104                        /* the player */
#define ODTW_Y (WYS - ODTW_H)
#define LISTA_H (ODTW_Y - LISTA_Y)
#define WIERSZ_H 36                       /* a track */
#define ALBUM_H 52                        /* an album's heading */

/* A track of the library: the entry skarbiec gave and what the decoder said of it */
enum { U_NIEZNANY = 0, U_OPISANY, U_BLAD };
struct utwor {
    uint32_t id, generacja;
    int typ, stan;
    uint64_t rozmiar;
    int64_t zmieniono;
    char nazwa[K1_DOK_NAZWA];
    struct k1_muz_opis o;  /* U_OPISANY (or once played: from the whole file) */
};

extern struct k1_apl apl;
extern struct utwor utwory[K1_DOK_MAKS];
extern int n_utworow;
extern int kolejnosc[K1_DOK_MAKS];   /* the library's order (indexes into utwory) */
extern const char *komunikat;        /* a message over the player (NULL: none) */

/* kolejnosc.c (pure) */
int muz_przed(const struct utwor *a, const struct utwor *b); /* by performer, album, number, title */
void muz_uloz(const struct utwor *u, int n, int *kol);
/* The names shown: the tag, or what stands for it ("Nieznany wykonawca"; the title: the file's name without its
 * extension). */
const char *muz_tytul(const struct utwor *u, char *buf, size_t n);
const char *muz_wykonawca(const struct utwor *u);
const char *muz_album(const struct utwor *u);
int muz_ten_sam_album(const struct utwor *a, const struct utwor *b);
/* "FLAC · 24 bity · 96 kHz" — what the file is (its type, its bits when lossless, its rate) */
void muz_szczegoly(const struct k1_muz_opis *o, char *t, size_t n);

/* biblioteka.c */
void biblioteka_start(void);
struct utwor *utwor(uint32_t id);
int pozycja_utworu(uint32_t id);     /* among kolejnosc, -1: none */
void biblioteka_opis(uint32_t id, const struct k1_muz_opis *o, int z_calego);
void biblioteka_blad(uint32_t id, int zly); /* no description; `zly`: playing showed the file is not music */
void biblioteka_dalej(void);         /* the decoder is free: the next track without a description */
void biblioteka_czytaj(uint32_t id, uint32_t kawalek); /* DOK_CZYTAJ of a piece (the decoder's file) */
void wybierz(void);                  /* "Otwórz…": the file picker with music only */

/* dekoder.c */
void dekoder_start(void);
int dekoder_wolny(void);
int dekoder_zadaj(const struct utwor *u, int tryb); /* 0, or -1 (busy, too big) */
void dekoder_przerwij(void);         /* the GRAJ job is no longer wanted */
int dekoder_tresc(const struct k1_komunikat *k, int fd); /* DOK_TRESC: 1 when it was its piece */
int dekoder_wynik(const struct k1_komunikat *k);         /* DOK_WYNIK: 1 when it was about its piece */
int dekoder_zegar(void);             /* ms until it wants to be called again, -1: never */

/* granie.c */
enum { G_NIC = 0, G_LADUJE, G_GRA, G_PAUZA, G_BLAD };
extern int g_stan;
extern uint32_t g_id;                /* the track played (0: none) */
void granie_start(void);
void graj(uint32_t id);              /* this track from its start */
void graj_pauza(void);               /* play ↔ pause */
void graj_krok(int krok);            /* the next (+1) / the previous (-1) track of the library */
void graj_przewin(uint64_t ramka);   /* to this frame (within what is decoded) */
uint64_t graj_pozycja(void);         /* the frame heard now */
uint64_t graj_zdekodowane(void);     /* frames decoded so far */
uint64_t graj_dlugosc(void);         /* frames in all (the description's length until all are decoded) */
const struct k1_muz_opis *graj_opis(void); /* of the track played, NULL: none */
void granie_opis(uint32_t id, const struct k1_muz_opis *o);
void granie_czesc(uint32_t id, uint32_t ramki, uint32_t nr, int ostatnia, int fd);
void granie_blad(uint32_t id, int kod);
void granie_nadzorca_dzwiek(int fd); /* DZWIEK_KANAL from nadzorca */
void granie_koniec(void);            /* the window closes */
int granie_zegar(void);

/* lista.c */
void lista_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int lista_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk); /* 1 when it was its */
void lista_przewin(int32_t dy);
void lista_pokaz(uint32_t id);       /* scroll so that the track is seen */

/* odtwarzacz.c */
void odtwarzacz_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int odtwarzacz_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk);
void odznaka(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int jakosc, int mala);
int32_t odznaka_szer(int jakosc, int mala);

#endif
