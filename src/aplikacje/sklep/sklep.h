/* K1 Sklep — what the parts of the window share (main.c: the state from nadzorca, the pointer and the keys; widok.c: the
 * tiles, the details, the question). */
#ifndef K1_SKLEP_APL_H
#define K1_SKLEP_APL_H

#include "k1_aplikacja.h"
#include "k1_komunikat.h"
#include "k1_uslugi.h"

#define TAG "K1-SKLEP"
#define FD_NADZORCA 4

#define WKROTCE (K1_STREFY_MAKS + 1) /* the tile "Wkrótce" (k1: tymczasowe — usunąć w 0.14.0 krok 3, with Discord's row) */

extern struct k1_apl apl;

/* What nadzorca said of each application from the Sklep (STREFA_STAN obiekt K1_STREFA_STAN_SKLEP) and of the catalog. */
struct sklep_stan {
    int znany;               /* a state came */
    int32_t stan, mib, d, blad;
};
extern struct sklep_stan stany[K1_STREFY_MAKS + 1];
extern int32_t katalog, siec; /* K1_SKLEP_KAT_*; 1: K1 has a network */
extern int wybrana;           /* the tile whose details are shown: a zone, WKROTCE */
extern int pytanie, z_danymi; /* the question "Usunąć…?" is open; its box "Usuń też dane aplikacji" */
extern int najechany;         /* the button or the tile under the pointer (widok_pod), -1 */

/* widok.c — the only layout: drawing and clicks take it from the same place */
enum { W_KAFELEK = 0, W_ZAINSTALUJ = 100, W_OTWORZ, W_USUN, W_P_DANE, W_P_ANULUJ, W_P_USUN };
int widok_kafelki(int *nr);  /* the tiles in order: zones, then WKROTCE; how many */
void widok_rysuj(struct k1_obraz *o, const struct k1_motyw *m);
int widok_pod(int32_t x, int32_t y); /* W_KAFELEK + i (the tile i), W_* — or -1 */

#endif
