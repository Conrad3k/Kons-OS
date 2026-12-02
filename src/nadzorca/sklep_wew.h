/* K1 nadzorca — what the three parts of the images of the applications from the Sklep share (0.14.0 step 2b, ADR 0066
 * pkt 6): sklep.c does one job on an application's image in skarbiec — a list of steps (kroki) on its objects;
 * sklep_spis.c reads after the start what skarbiec holds and tidies what a stopped job left; sklep_obrazy.c decides
 * which image an application runs (an update downloaded in the background, its first start, the switch, the way back).
 * Part of nadzorca. */
#ifndef K1_SKLEP_WEW_H
#define K1_SKLEP_WEW_H

#include "nadzorca.h"

#define LINIA_MAKS 160

/* A job (sk.praca). INSTALUJ, USUN: the user's (the Sklep window, Ustawienia) or the test program's; the rest K1's own. */
enum { P_INSTALUJ = 1, P_USUN, P_AKTUALIZUJ, P_ZATWIERDZ, P_WYCOFAJ, P_SPRZATAJ, P_SPIS };

/* A step: delete one object; delete the pieces of a place (from the last one down, so what is left is always pieces
 * 0..k — sklep_spis.c finds them by piece 0); write K1_OB_OBRAZ_NOWY; download into a place (its line last); read one
 * object (SPIS, and piece 0 before tidying a place). */
enum { K_USUN, K_KAWALKI, K_ZNACZNIK, K_POBIERZ, K_CZYTAJ };
struct krok {
    int rodzaj;
    unsigned miejsce;
    uint32_t obiekt;  /* K_USUN, K_CZYTAJ */
    uint32_t ile;     /* K_KAWALKI: pieces 0..ile-1 */
    int gdy_jest;     /* K_KAWALKI: only when the K_CZYTAJ before it found its object */
};
#define KROKI_MAKS 8

struct sklep_praca {
    int nr, praca, z_testu, wynik, z_danymi;
    struct krok kroki[KROKI_MAKS];
    int n, i;
    int pobrane;        /* our end of the pair (bytes from the download zone) */
    int dla_strefy;     /* the zone's end, until its VMM takes it */
    char linia[LINIA_MAKS];
    size_t linia_dl;
    struct k1_obraz_strefy o;
    uint64_t przyjete;  /* bytes of the image (and then of the footer) received */
    uint32_t w_buforze, kawalek;
    uint32_t czeka;     /* the object whose answer we wait for, 0: none */
    int jest;           /* the last K_CZYTAJ found its object */
    uint32_t usuniete;  /* objects K_USUN and K_KAWALKI deleted (not: were not there) */
    char czytane[3][LINIA_MAKS]; /* SPIS: the lines of places 0 and 1, the mark (its byte as '0' / '1') */
    double od;
};
extern struct sklep_praca sk;

/* sklep.c */
int sklep_wolny(void); /* no job, the download zone and the writing program idle */
/* Starts job `praca` for zone nr with the steps `k` (n of them; a K_POBIERZ step downloads the image the catalog names
 * — sklep_katalog_linia): 0, or -1 (refused, logged). */
int sklep_zacznij(int nr, int praca, const struct krok *k, int n, int z_testu, int z_danymi);
uint32_t sklep_kawalki(const char *linia); /* pieces of the image of `linia` ("": 0) */

/* sklep_spis.c */
void sklep_spis_koniec(void); /* a P_SPIS job ended: what skarbiec holds of sk.nr */

/* sklep_obrazy.c */
void sklep_obrazy_koniec(void); /* a job ended: its effect on what K1 knows (sk.wynik: 0 good) */

#endif
