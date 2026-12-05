/* K1 Instalator (window) — state shared by the modules (0.7.5 split): main.c (state, nadzorca's messages,
 * buttons, mouse and keys), ekrany.c (drawing of each screen). Since 0.10.5 step 1 (D3) it installs only: the update
 * of K1 on a disk is in Ustawienia → Aktualizacje (a card with a link there). */
#ifndef K1_INSTALACJA_H
#define K1_INSTALACJA_H

#include <stddef.h>
#include <stdint.h>

#include "k1_aplikacja.h"
#include "k1_mapa.h"

#define TAG "K1-INSTALACJA"
#define FD_NADZORCA 4
#define LEWO 28
#define GORA (K1_OKNO_TYTUL + 14)
#define DYSKI_Y (K1_OKNO_TYTUL + 112)
#define DYSK_H 60
#define PRZ_H 36
#define POLE_W 260
#define POLE_H 38

enum { S_SZUKAM, S_LISTA, S_POTWIERDZ, S_POSTEP, S_GOTOWE, S_BLAD, S_SB, S_GDZIE, S_OBOK };

extern struct k1_apl apl;
extern int stan;
struct czesc { /* 0.14.8 step 1 (ADR 0072): a segment of the disk's map (INST_CZESC) */
    int32_t rodzaj, od, mib, flagi, nr; /* K1_CZ_*, start and size in MiB, K1_CZ_FL_*, the GPT entry (0: free) */
};
struct dysk {
    int32_t mib, rodzaj, k1, sektor, zajety;
    int32_t ab_zapas, ab_slot; /* A/B (0.7.0): the other slot's version, the running slot (0: no A/B) */
    int32_t mapa, mapa_flagi, n_czesci, n_oczekiwane; /* K1_MAPA_* (0: no map), K1_MAPA_FL_*, segments (INST_MAPA b) */
    struct czesc czesci[K1_MAPA_CZESCI];
};
extern struct dysk dyski[K1_INST_DYSKI_MAKS];
extern int32_t sb, sbk, sb_prawdziwy, sb_wynik; /* Secure Boot (SB_STAN); sb = -1: not known yet */
extern int n_dyskow, zrodlo, wybrany, procent, etap, wynik, wpis; /* wpis: K1_WPIS_* (0.14.8 step 1) */
extern char pole[64];                           /* the "USUŃ" field */
extern size_t pole_dl;
extern int hover; /* 0..7 disk, 10 primary button, 11 secondary button, 12 the Secure Boot link, 13 the Ustawienia link,
                   * 14 the switch D1, 20.. the places of "Gdzie zainstalować K1?" (0.14.8 step 2) */
#define SB_LINK "Secure Boot…"
#define AKT_LINK "Otwórz Ustawienia → Aktualizacje"
#define KARTA_H 92
#define USUN_PRZYCISK "Usuń wszystko i zainstaluj"
/* The map in a disk's card (0.14.8 step 1, D2 sketch B): the bar's top in the card (lower under the line about K1), the
 * legend in two columns below it */
#define MAPA_Y 42
#define MAPA_Y_K1 62
#define PASEK_H 10
#define LEGENDA_WIERSZ 22
#define LEGENDA_KOLUMNA 250

int32_t wersja_dysku(int i); /* -1 = no K1, 0 = K1 without a manifest (0.5.9–0.6.1), else the version */
int zainstalowany(void);     /* K1 runs from a disk of this computer (0.7.2) */
int karta_y(void);           /* the card "the update is in Ustawienia" (0.10.5 step 1): its top, -1 not shown */
int potwierdzone(void);      /* the field says "usuń" */
int32_t przyciski_y(void);
void przyciski(struct k1_przycisk p[2]);
int32_t dysk_y(int i); /* the card of disk i (0.14.8 step 1): its top; dysk_y(n_dyskow) — just below the last one */
int32_t dysk_h(int i);

/* mapa_dysku.c (0.14.8 step 1, ADR 0072) */
struct pozycja { /* an item of the legend: a group of kinds with its colour, how many partitions, MiB together */
    const char *nazwa;
    uint32_t kolor; /* 0: the theme's (free room — an outline; the boot partitions — tekst3; K1 — the accent) */
    int grupa, ile, bitlocker;
    int64_t mib;
};
int mapa_legenda(int i, struct pozycja *p); /* the legend of disk i's map (K1_CZ_RODZAJ_MAKS + 1 at most); 0: no bar */
void mapa_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t y);    /* the bar and legend in the card */
int32_t mapa_co_zniknie(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t y); /* returns the y below it */
void mapa_rozmiar(int64_t mib, char *b, size_t n); /* "786 MB", "3,4 GB", "472 GB" — as the disk's description */

int32_t mapa_rysuj_pasek(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t x, int32_t y, int32_t w); /* y below */

/* obok.c (0.14.8 step 2, ADR 0076): K1 beside another system */
enum { CEL_CALY, CEL_OBOK, CEL_W_MIEJSCU_K1, CEL_USUN, CEL_W_PARTYCJI }; /* what the confirmation is about */
enum { MIEJSCE_CALY, MIEJSCE_WOLNE, MIEJSCE_K1 };          /* what a disk offers */
#define OPCJE 3
#define OPCJA_H 76
#define PRZELACZNIK "Uruchamiaj K1 domyślnie"
struct opcja {
    int cel;
    const char *tytul;
    char opis[200];
    int dostepna;
    int czesc; /* CEL_W_PARTYCJI: the partition (its segment in the map) */
};
extern int cel, opcja, domyslnie; /* the place chosen; the highlighted place of S_GDZIE; the switch D1 (off) */
extern int partycja;              /* CEL_W_PARTYCJI: the partition chosen (its segment), else -1 */
/* Disk i: MIEJSCE_CALY (only the whole disk), MIEJSCE_WOLNE (another system, no K1: its largest free space → *od, *mib
 * in MiB), MIEJSCE_K1 (K1 beside another system: K1's place with the free space next to it). */
int miejsce_dysku(int i, int32_t *od, int32_t *mib);
int inne_systemy(int i);                    /* disk i has a partition neither K1's nor free (its map) */
int bitlocker(int i);                       /* a partition of disk i is encrypted with BitLocker */
int opcje(int i, struct opcja *o);          /* the places "Gdzie zainstalować K1?" offers for disk i (OPCJE at most) */
int partycja_dla_k1(int i);                 /* 0.16.0 (ADR 0081): the smallest partition of disk i K1 may take, or -1 */
int32_t opcja_y(int j);
int32_t przelacznik_y(void); /* the switch D1 on S_OBOK: its top, -1 not shown */
void rysuj_gdzie(struct k1_obraz *o, const struct k1_motyw *m);
void rysuj_obok(struct k1_obraz *o, const struct k1_motyw *m);

/* ekrany.c */
void rysuj(struct k1_obraz *o, const struct k1_motyw *m);
void opis_dysku(int i, char *buf, size_t n); /* "Dysk NVMe · 512 GB" */

#endif
