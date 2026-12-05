/* K1 Instalator (window) — K1 beside another system (0.14.8 step 2, ADR 0076): on a disk with another system (a GPT read
 * whole) the window asks "Gdzie zainstalować K1?" — beside it in the largest free space (at least 16 GB, the owner's
 * D3), in a partition made for K1 in Windows (0.16.0, ADR 0081: its files go — the typed USUŃ), or the whole disk; on a disk where K1 already is beside another system — K1 anew in its own place, K1 away from
 * the disk, or the whole disk. Then, beside: what happens, a warning about BitLocker's recovery key, and the owner's D1
 * switch "Uruchamiaj K1 domyślnie" (off). Only the map from nadzorca (kinds and sizes); nadzorca and the writing program
 * check the same space again (k1_okno_wybierz) — the window only offers it. */
#include <stdio.h>
#include <string.h>

#include "k1_opis_klient.h"
#include "k1_okno_zapisu.h"
#include "instalacja.h"

int cel = CEL_CALY, opcja = -1, domyslnie, partycja = -1;

/* Text in lines (split at '\n'), `krok` apart. */
static void linie(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, int32_t krok, const char *t, uint32_t kolor,
                  int32_t w)
{
    char b[200];
    while (*t) {
        size_t n = strcspn(t, "\n");
        snprintf(b, sizeof b, "%.*s", (int)n, t);
        k1_tekst(o, cz, x, y, b, kolor, w);
        y += krok;
        t += n + (t[n] == '\n');
    }
}

static int k1_czesc(const struct czesc *c)
{
    return c->rodzaj == K1_CZ_K1_EFI || c->rodzaj == K1_CZ_K1_DANE;
}

/* The map of disk i, whole and clean (the only kind K1 is added to): 1 or 0. */
static int mapa_czysta(int i)
{
    const struct dysk *d = &dyski[i];
    return d->mapa == K1_MAPA_GPT && d->mapa_flagi == 0 && d->n_czesci > 0 && d->n_czesci == d->n_oczekiwane;
}

/* K1's place on disk i: its K1-EFI and K1-DANE with only free space between, the free space next to them too — its
 * segments a..b (as k1_okno_miejsce_k1). 0 or -1. */
static int miejsce_k1(int i, int *a, int *b)
{
    const struct dysk *d = &dyski[i];
    int j, efi = -1, dane = -1, n = 0;
    for (j = 0; j < d->n_czesci; j++)
        if (k1_czesc(&d->czesci[j])) {
            n++;
            if (d->czesci[j].rodzaj == K1_CZ_K1_EFI)
                efi = j;
            else
                dane = j;
        }
    if (n != 2 || efi < 0 || dane < 0)
        return -1;
    *a = efi < dane ? efi : dane;
    *b = efi < dane ? dane : efi;
    for (j = *a + 1; j < *b; j++)
        if (d->czesci[j].rodzaj != K1_CZ_WOLNE)
            return -1;
    if (*a > 0 && d->czesci[*a - 1].rodzaj == K1_CZ_WOLNE)
        (*a)--;
    if (*b + 1 < d->n_czesci && d->czesci[*b + 1].rodzaj == K1_CZ_WOLNE)
        (*b)++;
    return 0;
}

int miejsce_dysku(int i, int32_t *od, int32_t *mib)
{
    const struct dysk *d = &dyski[i];
    int j, a, b, k1 = 0, w = -1;
    if (i < 0 || i >= n_dyskow || !mapa_czysta(i))
        return MIEJSCE_CALY;
    for (j = 0; j < d->n_czesci; j++) {
        const struct czesc *c = &d->czesci[j];
        k1 += k1_czesc(c);
        if (c->rodzaj == K1_CZ_WOLNE && (w < 0 || c->mib > d->czesci[w].mib))
            w = j;
    }
    if (!inne_systemy(i))
        return MIEJSCE_CALY;
    if (k1 == 0) {
        *od = w >= 0 ? d->czesci[w].od : 0;
        *mib = w >= 0 ? d->czesci[w].mib : 0;
        return MIEJSCE_WOLNE;
    }
    if (miejsce_k1(i, &a, &b) != 0)
        return MIEJSCE_CALY;
    *od = d->czesci[a].od;
    *mib = d->czesci[b].od + d->czesci[b].mib - d->czesci[a].od;
    return MIEJSCE_K1;
}

/* As k1_okno_partycja (nadzorca and the writing program check it again on the map they hold): partition j of disk i
 * with Microsoft's basic data type, no BitLocker, an NTFS one neither the first nor the largest NTFS one (that is
 * Windows), and with the free space next to it at least 16 GB; no K1 on the disk. 1 or 0. */
static int partycja_wolno(int i, int j)
{
    const struct dysk *d = &dyski[i];
    const struct czesc *c = &d->czesci[j];
    int a = j, b = j, k, dane = c->rodzaj == K1_CZ_DANE, wczesniej = 0, wiekszy = 0;
    if (!mapa_czysta(i) || (c->rodzaj != K1_CZ_WINDOWS && c->rodzaj != K1_CZ_DANE) || (c->flagi & (int32_t)K1_CZ_FL_BITLOCKER))
        return 0;
    for (k = 0; k < d->n_czesci; k++) {
        if (k1_czesc(&d->czesci[k]))
            return 0;
        wczesniej |= k < j && d->czesci[k].rodzaj == K1_CZ_WINDOWS;
        wiekszy |= k != j && d->czesci[k].rodzaj == K1_CZ_WINDOWS && d->czesci[k].mib > c->mib;
    }
    if (a > 0 && d->czesci[a - 1].rodzaj == K1_CZ_WOLNE)
        a--;
    if (b + 1 < d->n_czesci && d->czesci[b + 1].rodzaj == K1_CZ_WOLNE)
        b++;
    return (dane || (wczesniej && wiekszy)) && d->czesci[b].od + d->czesci[b].mib - d->czesci[a].od >= (int32_t)K1_OKNO_MIN_MIB;
}

/* The smallest one: a partition made for K1 is rarely larger than the user's other data. */
int partycja_dla_k1(int i)
{
    int j, w = -1;
    if (i < 0 || i >= n_dyskow)
        return -1;
    for (j = 0; j < dyski[i].n_czesci; j++)
        if (partycja_wolno(i, j) && (w < 0 || dyski[i].czesci[j].mib < dyski[i].czesci[w].mib))
            w = j;
    return w;
}

int inne_systemy(int i)
{
    for (int j = 0; j < dyski[i].n_czesci; j++)
        if (dyski[i].czesci[j].rodzaj != K1_CZ_WOLNE && !k1_czesc(&dyski[i].czesci[j]))
            return 1;
    return 0;
}

int bitlocker(int i)
{
    for (int j = 0; j < dyski[i].n_czesci; j++)
        if (dyski[i].czesci[j].flagi & (int32_t)K1_CZ_FL_BITLOCKER)
            return 1;
    return 0;
}

int opcje(int i, struct opcja *o)
{
    int32_t od = 0, mib = 0;
    int r = miejsce_dysku(i, &od, &mib), n = 0;
    char s[24];
    mapa_rozmiar(mib, s, sizeof s);
    if (r == MIEJSCE_WOLNE) {
        int p = partycja_dla_k1(i);
        o[n] = (struct opcja){ CEL_OBOK, "Obok innych systemów", "", mib >= (int32_t)K1_OKNO_MIN_MIB, -1 };
        if (o[n].dostepna)
            snprintf(o[n].opis, sizeof o[n].opis, "W wolnym miejscu (%s). Windows i inne partycje zostają.", s);
        else
            snprintf(o[n].opis, sizeof o[n].opis, "Za mało wolnego miejsca (%s, potrzeba 16 GB). Zrób więcej w Windowsie:\n"
                                                  "Zarządzanie dyskami → Zmniejsz wolumin (zostaw je nieprzydzielone).", s);
        n++;
        if (p >= 0) { /* 0.16.0 (ADR 0081): a partition made for K1 in Windows ("Nowy K") */
            mapa_rozmiar(dyski[i].czesci[p].mib, s, sizeof s);
            o[n] = (struct opcja){ CEL_W_PARTYCJI, "W partycji przygotowanej dla K1", "", 1, p };
            snprintf(o[n++].opis, sizeof o[0].opis, "K1 zajmie partycję %s (%s). Wszystko na niej zniknie.\n"
                                                    "Windows i inne partycje zostają.",
                     s, dyski[i].czesci[p].rodzaj == K1_CZ_WINDOWS ? "NTFS" : "FAT lub exFAT");
        }
    } else if (r == MIEJSCE_K1) {
        o[n] = (struct opcja){ CEL_W_MIEJSCU_K1, "Od nowa w miejscu K1", "", 1, -1 };
        snprintf(o[n++].opis, sizeof o[0].opis, "K1 zajmie znowu swoje miejsce (%s). Windows i inne partycje zostają.", s);
        o[n++] = (struct opcja){ CEL_USUN, "Usuń K1 z tego dysku", "Miejsce K1 wróci jako wolne. Twoje pliki w K1 znikną.", 1, -1 };
    }
    o[n++] = (struct opcja){ CEL_CALY, "Cały dysk", "Wszystko, co jest na tym dysku, zostanie usunięte.", 1, -1 };
    return n;
}

int32_t opcja_y(int j)
{
    return DYSKI_Y + j * (OPCJA_H + 8);
}

void rysuj_gdzie(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct opcja p[OPCJE];
    char buf[120];
    int n = opcje(wybrany, p);
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, "Gdzie zainstalować K1?", k1_kolor(m->tekst, 255), 0);
    opis_dysku(wybrany, buf, sizeof buf);
    k1_tekst(o, K1_CZ_MALA, LEWO, GORA + 50, buf, k1_kolor(m->tekst2, 255), 0);
    mapa_rysuj_pasek(o, m, wybrany, LEWO, GORA + 66, apl.szer - 2 * LEWO);
    for (int j = 0; j < n; j++) {
        int32_t y = opcja_y(j), w = apl.szer - 2 * LEWO;
        uint32_t t = p[j].dostepna ? m->tekst : m->tekst3;
        if (j == opcja)
            k1_zaokraglony(o, LEWO, (float)y, (float)w, OPCJA_H, 10, k1_kolor(m->zaznaczenie, 255));
        else if (hover == 20 + j && p[j].dostepna)
            k1_zaokraglony(o, LEWO, (float)y, (float)w, OPCJA_H, 10, k1_kolor(m->najechanie, 255));
        k1_obrys(o, LEWO, (float)y, (float)w, OPCJA_H, 10, j == opcja ? 1.5f : 1.0f,
                 k1_kolor(j == opcja ? m->akcent : m->tekst, j == opcja ? 255 : 36));
        k1_obrys(o, LEWO + 16, (float)y + 16, 16, 16, 8, 1.5f, k1_kolor(j == opcja ? m->akcent : t, j == opcja ? 255 : 120));
        if (j == opcja)
            k1_zaokraglony(o, LEWO + 20, (float)y + 20, 8, 8, 4, k1_kolor(m->akcent, 255));
        k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO + 48, y + 28, p[j].tytul, k1_kolor(t, 255), 0);
        linie(o, K1_CZ_MALA, LEWO + 48, y + 48, 17, p[j].opis, k1_kolor(p[j].dostepna ? m->tekst2 : m->akcent_tekst, 255), w - 64);
        snprintf(buf, sizeof buf, "miejsce %d", j + 1); /* the description of the screen */
        k1_el(K1_EL_WIERSZ, buf, LEWO, y, w, OPCJA_H, j == opcja);
    }
}

/* The top of what comes below the bar on S_OBOK (the warning, then the switch). */
static int32_t pod_paskiem(void)
{
    return GORA + 58 + 44 + (mapa_legenda(wybrany, NULL) > 0 ? PASEK_H : 0) + 16;
}

/* Beside another system: what happens, BitLocker, the switch D1. No typing — nothing of the others goes. */
void rysuj_obok(struct k1_obraz *o, const struct k1_motyw *m)
{
    char buf[200], s[24];
    int32_t od = 0, mib = 0, y = GORA + 58, w = apl.szer - 2 * LEWO;
    miejsce_dysku(wybrany, &od, &mib);
    mapa_rozmiar(mib, s, sizeof s);
    k1_tekst(o, K1_CZ_TYTUL, LEWO, GORA + 26, "K1 obok innych systemów", k1_kolor(m->tekst, 255), 0);
    snprintf(buf, sizeof buf, "K1 zajmie wolne miejsce na dysku (%s).\nWindows i inne partycje zostaną nietknięte.", s);
    linie(o, K1_CZ_TEKST, LEWO, y, 22, buf, k1_kolor(m->tekst, 255), w);
    mapa_rysuj_pasek(o, m, wybrany, LEWO, y + 44, w);
    y = pod_paskiem();
    if (bitlocker(wybrany)) {
        k1_zaokraglony(o, LEWO, (float)y, (float)w, 92, 10, k1_kolor(m->pole, 255));
        k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO + 16, y + 26, "Najpierw zapisz klucz odzyskiwania BitLockera.",
                 k1_kolor(m->akcent_tekst, 255), w - 32);
        linie(o, K1_CZ_MALA, LEWO + 16, y + 48, 17,
              "Windows na tym dysku jest zaszyfrowany i po instalacji może raz o niego poprosić.\n"
              "W Windowsie wyszukaj „Zarządzaj funkcją BitLocker” → „Utwórz kopię zapasową\nklucza odzyskiwania”.",
              k1_kolor(m->tekst2, 255), w - 32);
        y += 104;
    }
    k1_przelacznik(o, m, LEWO, y + 4, domyslnie, 0);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO + 50, y + 18, PRZELACZNIK, k1_kolor(m->tekst, 255), 0);
    k1_el(K1_EL_PRZYCISK, PRZELACZNIK, LEWO, y, w, 28, (unsigned)domyslnie);
    k1_tekst(o, K1_CZ_MALA, LEWO + 50, y + 40,
             domyslnie ? "Komputer będzie startował z K1. Inny system wybierzesz z menu startowego (F12, Esc albo F8)."
                       : "Komputer będzie startował jak dotąd. K1 wybierzesz z menu startowego (F12, Esc albo F8).",
             k1_kolor(m->tekst2, 255), w - 50);
}

int32_t przelacznik_y(void)
{
    int32_t od, mib;
    if (stan != S_OBOK || miejsce_dysku(wybrany, &od, &mib) != MIEJSCE_WOLNE)
        return -1;
    return pod_paskiem() + (bitlocker(wybrany) ? 104 : 0);
}
