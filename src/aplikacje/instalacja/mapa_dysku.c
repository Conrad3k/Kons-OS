/* K1 Instalator (window) — the map of a disk (0.14.8 step 1, ADR 0072; the owner's D2: sketch B, like Ustawienia →
 * Miejsce): a thin bar with every partition in its group's colour where it lies on the disk, a legend in two columns,
 * and on the confirmation what disappears. Only kinds and sizes from nadzorca (INST_MAPA, INST_CZESC) — never a name
 * from a disk. The groups are one table: a new kind of partition is a row here and in K1_RODZAJE_CZESCI. */
#include <stdio.h>
#include <string.h>

#include "k1_opis_klient.h"
#include "instalacja.h"

enum { G_WINDOWS, G_ODZYSK, G_DANE, G_LINUX, G_MACOS, G_NIEZNANA, G_K1, G_START, G_WOLNE, GRUP };
enum { K_STALY, K_AKCENT, K_TEKST3, K_OBRYS }; /* where the colour comes from: the row, or the theme */

static const struct {
    const char *nazwa, *nazwy; /* one, more */
    const char *opis;          /* what goes with it (the confirmation); NULL: nothing more to say */
    uint32_t kolor;
    int skad;
} grupy[GRUP] = {
    [G_WINDOWS] = { "Windows", "Windows", "system Windows, programy i wszystkie pliki na nim", 0x6f8fb3, K_STALY },
    [G_ODZYSK] = { "Odzyskiwanie Windows", "Odzyskiwanie Windows", NULL, 0xa9b8c8, K_STALY },
    [G_DANE] = { "partycja z danymi", "partycje z danymi", "wszystkie pliki na niej", 0xc9a27e, K_STALY },
    [G_LINUX] = { "Linux", "Linux", "system Linux i wszystkie pliki na nim", 0x8a9a7b, K_STALY },
    [G_MACOS] = { "macOS", "macOS", "system macOS i wszystkie pliki na nim", 0xa67f8e, K_STALY },
    [G_NIEZNANA] = { "nieznana partycja", "nieznane partycje", "to, co jest na niej", 0x9c9790, K_STALY },
    [G_K1] = { "Kons K1", "Kons K1", "Twoje pliki, hasło i sesje przeglądarki", 0, K_AKCENT },
    [G_START] = { "partycja startowa", "partycje startowe", NULL, 0, K_TEKST3 },
    [G_WOLNE] = { "wolne miejsce", "wolne miejsce", NULL, 0, K_OBRYS },
};

static const uint8_t grupa_rodzaju[K1_CZ_RODZAJ_MAKS + 1] = {
    [K1_CZ_WOLNE] = G_WOLNE,      [K1_CZ_NIEZNANA] = G_NIEZNANA, [K1_CZ_EFI] = G_START,   [K1_CZ_MSR] = G_START,
    [K1_CZ_WINDOWS] = G_WINDOWS,  [K1_CZ_WIN_ODZYSK] = G_ODZYSK, [K1_CZ_DANE] = G_DANE,   [K1_CZ_LINUX] = G_LINUX,
    [K1_CZ_MACOS] = G_MACOS,      [K1_CZ_K1_EFI] = G_K1,         [K1_CZ_K1_DANE] = G_K1,
};

static int grupa(const struct czesc *c)
{
    return c->rodzaj >= 0 && c->rodzaj <= (int32_t)K1_CZ_RODZAJ_MAKS ? grupa_rodzaju[c->rodzaj] : G_NIEZNANA;
}

static uint32_t kolor(const struct k1_motyw *m, int g)
{
    return grupy[g].skad == K_AKCENT ? m->akcent : grupy[g].skad == K_TEKST3 ? m->tekst3 : grupy[g].kolor;
}

void mapa_rozmiar(int64_t mib, char *b, size_t n)
{
    double gb = (double)mib * 1048576.0 / 1e9;
    if (gb < 1)
        snprintf(b, n, "%d MB", (int)(gb * 1000 + 0.5));
    else if (gb < 10)
        snprintf(b, n, "%d,%d GB", (int)(gb * 10 + 0.5) / 10, (int)(gb * 10 + 0.5) % 10);
    else if (gb < 999.5)
        snprintf(b, n, "%d GB", (int)(gb + 0.5));
    else if ((int)(gb / 100 + 0.5) % 10 == 0)
        snprintf(b, n, "%d TB", (int)(gb / 100 + 0.5) / 10);
    else
        snprintf(b, n, "%d,%d TB", (int)(gb / 100 + 0.5) / 10, (int)(gb / 100 + 0.5) % 10);
}

int mapa_legenda(int i, struct pozycja *p)
{
    struct pozycja t[GRUP];
    const struct dysk *d = &dyski[i];
    int g, n = 0;
    if (d->mapa != K1_MAPA_GPT || d->n_czesci == 0 || d->n_czesci != d->n_oczekiwane)
        return 0;
    memset(t, 0, sizeof t);
    for (int j = 0; j < d->n_czesci; j++) {
        g = grupa(&d->czesci[j]);
        t[g].ile++;
        t[g].mib += d->czesci[j].mib;
        t[g].bitlocker |= (d->czesci[j].flagi & (int32_t)K1_CZ_FL_BITLOCKER) != 0;
    }
    for (g = 0; g < GRUP; g++) { /* in the table's order: the systems first, the free room last */
        if (t[g].ile == 0)
            continue;
        t[g].grupa = g;
        t[g].nazwa = t[g].ile > 1 ? grupy[g].nazwy : grupy[g].nazwa;
        if (p != NULL)
            p[n] = t[g];
        n++;
    }
    return n;
}

/* The columns [x0, x1) of the bar: the whole rounded bar drawn into a view of only those columns (as in Miejsce). */
static void wycinek(struct k1_obraz *o, int32_t x, int32_t w, int32_t y, int32_t x0, int32_t x1, uint32_t c)
{
    struct k1_obraz v;
    if (x1 <= x0)
        return;
    v = (struct k1_obraz){ o->px + (size_t)y * o->krok + (size_t)x0, (uint32_t)(x1 - x0), PASEK_H, o->krok };
    k1_zaokraglony(&v, (float)(x - x0), 0, (float)w, PASEK_H, PASEK_H / 2.0f, c);
}

/* The bar from x, w wide: each partition where it lies (at least 3 px), 2 px apart; free room — a dashed outline. */
static void pasek(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t x, int32_t y, int32_t w)
{
    const struct dysk *d = &dyski[i];
    double na_mib = d->mib > 0 ? (double)w / (double)d->mib : 0;
    int32_t koniec_poprz = x - 2;
    k1_zaokraglony(o, (float)x, (float)y, (float)w, PASEK_H, PASEK_H / 2.0f, k1_kolor(m->tekst, 16));
    for (int j = 0; j < d->n_czesci; j++) {
        const struct czesc *c = &d->czesci[j];
        int g = grupa(c);
        int32_t x0 = x + (int32_t)((double)c->od * na_mib + 0.5), x1 = x + (int32_t)((double)(c->od + c->mib) * na_mib + 0.5);
        if (x0 < koniec_poprz + 2)
            x0 = koniec_poprz + 2;
        if (x1 < x0 + 3)
            x1 = x0 + 3;
        if (x1 > x + w)
            x1 = x + w;
        if (j + 1 < d->n_czesci && x1 - x0 > 5) /* a gap before the next one */
            x1 -= 2;
        if (g == G_WOLNE)
            for (int32_t k = x0 + 2; k + 4 <= x1 - 2; k += 8) {
                k1_prostokat(o, k, y, 4, 1, k1_kolor(m->tekst2, 120));
                k1_prostokat(o, k, y + PASEK_H - 1, 4, 1, k1_kolor(m->tekst2, 120));
            }
        else
            wycinek(o, x, w, y, x0, x1, k1_kolor(kolor(m, g), 255));
        koniec_poprz = x1;
    }
}

int32_t mapa_rysuj_pasek(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t x, int32_t y, int32_t w)
{
    if (mapa_legenda(i, NULL) == 0)
        return y;
    pasek(o, m, i, x, y, w);
    return y + PASEK_H;
}

/* The square of a group: its colour, the free room only outlined. */
static void znak(struct k1_obraz *o, const struct k1_motyw *m, int g, float x, float y, float r)
{
    if (g == G_WOLNE)
        k1_obrys(o, x, y, r, r, 3, 1.0f, k1_kolor(m->tekst2, 200));
    else
        k1_zaokraglony(o, x, y, r, r, 3, k1_kolor(kolor(m, g), 255));
}

void mapa_rysuj(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t y)
{
    struct pozycja p[GRUP];
    int n = mapa_legenda(i, p);
    int32_t x = LEWO + 56, w = apl.szer - 2 * LEWO - 72;
    char b[96], r[24];
    if (n == 0)
        return;
    y += dyski[i].k1 ? MAPA_Y_K1 : MAPA_Y;
    pasek(o, m, i, x, y, w);
    for (int k = 0; k < n; k++) {
        int32_t lx = x + (k % 2) * LEGENDA_KOLUMNA, ly = y + 34 + (k / 2) * LEGENDA_WIERSZ;
        znak(o, m, p[k].grupa, (float)lx, (float)ly - 10, 10);
        mapa_rozmiar(p[k].mib, r, sizeof r);
        snprintf(b, sizeof b, "%s %s%s", p[k].nazwa, r, p[k].bitlocker ? " · BitLocker" : "");
        k1_tekst(o, K1_CZ_MALA, lx + 18, ly, b, k1_kolor(m->tekst2, 255), LEGENDA_KOLUMNA - 24);
        snprintf(b, sizeof b, "dysk %d, część %d", i + 1, k + 1); /* the description of the screen: never a disk's name */
        k1_el(K1_EL_WIERSZ, b, lx, ly - 14, LEGENDA_KOLUMNA - 6, 18, 0);
    }
}

int32_t mapa_co_zniknie(struct k1_obraz *o, const struct k1_motyw *m, int i, int32_t y)
{
    struct pozycja p[GRUP];
    int n = mapa_legenda(i, p);
    char b[128], r[24];
    if (n == 0)
        return y;
    pasek(o, m, i, LEWO, y, apl.szer - 2 * LEWO);
    y += 36;
    for (int k = 0; k < n; k++) {
        const char *opis = grupy[p[k].grupa].opis;
        if (p[k].grupa == G_WOLNE)
            continue;
        znak(o, m, p[k].grupa, LEWO, (float)y - 11, 12);
        mapa_rozmiar(p[k].mib, r, sizeof r);
        if (p[k].ile > 1)
            snprintf(b, sizeof b, "%d %s (%s%s)", p[k].ile, p[k].nazwa, r, p[k].bitlocker ? ", zaszyfrowane BitLockerem" : "");
        else
            snprintf(b, sizeof b, "%s (%s%s)", p[k].nazwa, r, p[k].bitlocker ? ", zaszyfrowany BitLockerem" : "");
        k1_tekst(o, K1_CZ_TEKST_MOCNA, LEWO + 22, y, b, k1_kolor(m->tekst, 255), apl.szer - 2 * LEWO - 22);
        if (opis != NULL)
            k1_tekst(o, K1_CZ_MALA, LEWO + 22, y + 19, opis, k1_kolor(m->tekst2, 255), apl.szer - 2 * LEWO - 22);
        y += opis != NULL ? 44 : 26;
    }
    return y;
}
