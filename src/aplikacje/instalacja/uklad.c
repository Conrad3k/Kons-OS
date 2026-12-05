/* K1 Instalator (window) — the state and the layout (0.14.8 step 1: apart from main.c so that the host picture of the
 * window, podglad_instalatora, draws with the same code): the disks, their cards, the buttons. */
#include <string.h>

#include "instalacja.h"

struct k1_apl apl;
int stan = S_SZUKAM;
struct dysk dyski[K1_INST_DYSKI_MAKS];
int32_t sb = -1, sbk, sb_prawdziwy, sb_wynik;
int n_dyskow, zrodlo, wybrany = -1, procent, etap, wynik, wpis;
char pole[64];
size_t pole_dl;
int hover = -1;

/* The version on disk `i`: -1 = no K1, 0 = K1 without a manifest (0.5.9–0.6.1), else the version. */
int32_t wersja_dysku(int i)
{
    if (!dyski[i].k1)
        return -1;
    return dyski[i].k1 & K1_INST_WERSJA ? dyski[i].k1 & 0xffffff : 0;
}

/* K1 runs from a disk of this computer (0.7.2): a disk with K1 whose K1-DANE is the one in use. */
int zainstalowany(void)
{
    int i;
    for (i = 0; i < n_dyskow; i++)
        if (dyski[i].k1 && dyski[i].zajety)
            return 1;
    return 0;
}

/* The card "the update is in Ustawienia" (0.10.5 step 1, D3): under the disks when the chosen one has K1, or in place
 * of the disks when there is nothing to copy and K1 runs from this computer's disk. */
int karta_y(void)
{
    if (stan != S_LISTA)
        return -1;
    if (zrodlo == 1)
        return wybrany >= 0 && dyski[wybrany].k1 ? dysk_y(n_dyskow) + 4 : -1;
    return zainstalowany() ? DYSKI_Y : -1;
}

/* Whether the field says "usuń" (any case, with or without the Polish letter). */
int potwierdzone(void)
{
    char t[16];
    size_t i = 0, j = 0;
    while (i < pole_dl && j < sizeof t - 1) {
        uint32_t kod;
        int l = k1_utf8(pole + i, (uint32_t)(pole_dl - i), &kod);
        i += (size_t)l;
        if (kod == 0x143 || kod == 0x144)
            kod = 'n';
        else if (kod >= 'A' && kod <= 'Z')
            kod = kod - 'A' + 'a';
        if (kod == ' ')
            continue;
        if (kod > 127)
            return 0;
        t[j++] = (char)kod;
    }
    t[j] = '\0';
    return strcmp(t, "usun") == 0;
}


int32_t przyciski_y(void)
{
    return apl.wys - 20 - PRZ_H;
}

/* The buttons at the bottom right: [0] the main one (accent), [1] the second one to its left; an absent one
 * has no label and no width (never hit). */
void przyciski(struct k1_przycisk p[2])
{
    const char *e1 = NULL, *e2 = NULL;
    int i;
    switch (stan) {
    case S_LISTA:
        if (zrodlo != 1)
            break; /* nothing to install from: no button (0.6.1) */
        if (wybrany >= 0 && dyski[wybrany].k1) /* 0.10.5 step 1: the update is in Ustawienia; 0.10.10 step 1: anew */
            e1 = "Zainstaluj od nowa";              /* also with the data in use (nadzorca: od_nowa.c) */
        else
            e1 = "Zainstaluj";
        break;
    case S_POTWIERDZ: /* 0.14.8 step 1 (D2): "Anuluj" is the main one — the wiping one is never the default */
        e1 = "Anuluj";
        e2 = cel == CEL_USUN            ? "Usuń K1"
             : cel == CEL_W_MIEJSCU_K1  ? "Zainstaluj od nowa"
             : cel == CEL_W_PARTYCJI    ? "Usuń partycję i zainstaluj"
                                        : USUN_PRZYCISK;
        break;
    case S_GDZIE: /* 0.14.8 step 2 */
        e1 = "Dalej";
        e2 = "Wróć";
        break;
    case S_OBOK: /* nothing of the others goes: no typing, "Zainstaluj" is the main one */
        e1 = "Zainstaluj";
        e2 = "Wróć";
        break;
    case S_GOTOWE:
        e1 = "Wyłącz komputer";
        break;
    case S_SB:
        if (sbk == K1_SBK_BRAK && sb_prawdziwy && sb != K1_SB_NIEZNANY)
            e1 = "Przygotuj klucz K1";
        else if (sbk == K1_SBK_CZEKA) /* also when the key was prepared before an earlier start (0.8.5) */
            e1 = "Uruchom ponownie";
        e2 = "Wróć";
        break;
    case S_BLAD:
        e1 = "Wróć";
        break;
    default:
        break;
    }
    p[0].etykieta = e1;
    p[1].etykieta = e2;
    for (i = 0; i < 2; i++) {
        p[i].w = p[i].etykieta ? k1_tekst_szer(K1_CZ_TEKST_MOCNA, p[i].etykieta) + 40 : 0;
        p[i].y = przyciski_y();
        p[i].h = PRZ_H;
        p[i].styl = i == 0 && !(stan == S_LISTA && wybrany >= 0 && dyski[wybrany].k1) ? K1_PRZ_GLOWNY : K1_PRZ_ZWYKLY;
    }
    p[0].x = apl.szer - LEWO - p[0].w;
    p[1].x = p[0].x - 12 - p[1].w;
}

/* The card of disk `i` (0.14.8 step 1, D2 sketch B): its top and height — taller with the map's bar and legend. dysk_y(n_dyskow)
 * is just below the last card. */
int32_t dysk_h(int i)
{
    int n = mapa_legenda(i, NULL);
    return n == 0 ? DYSK_H : (dyski[i].k1 ? MAPA_Y_K1 : MAPA_Y) + 34 + (n + 1) / 2 * LEGENDA_WIERSZ;
}

int32_t dysk_y(int i)
{
    int32_t y = DYSKI_Y;
    for (int j = 0; j < i && j < n_dyskow; j++)
        y += dysk_h(j) + 8;
    return y;
}
