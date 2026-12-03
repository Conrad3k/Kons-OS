/* K1 Sklep — the look (the owner's D2: sketch B "Kafelki", 2026-11-29; 0.14.5: sketch A "dwa panele", the owner
 * 2026-12-03 after "nieintuicyjne"): on the left the title and the tiles of the applications (two columns, 108 × 116: the
 * icon in the application's colour, the name, its state in one word), a hairline, on the right the details of the chosen
 * one — its icon, name and line from the Start menu; the button ALWAYS in the same place under them (Zainstaluj — muted
 * while it cannot be installed, the download's bar, Otwórz and Usuń) and under it one line why or how much (what went
 * wrong instead); a hairline; its whole description, wrapped; in two columns what it has access to and what not (the words
 * of K1_ZGODY), whether it remembers, the memory at start. Over all, when asked: "Usunąć …?" with the box "Usuń też dane
 * aplikacji" (D3: A — off). The layout is only here: drawing and clicks take the same rectangles (widok_pod). */
#include <stdio.h>
#include <string.h>

#include "k1_menu.h"
#include "k1_opis_klient.h"
#include "k1_rysuj.h"
#include "sklep.h"

#define LEWA_X 28
#define KAF_Y 96
#define KAF_W 108
#define KAF_H 116
#define KAF_ODST 8
#define KRESKA_X 268
#define PRAWA_X 292
#define PRAWA_W (apl.szer - PRAWA_X - 28)
#define AKCJA_Y 148
#define AKCJA_W 140
#define AKCJA_H 36
#define LINIA 20 /* the line of K1_CZ_MALA in wrapped text */
#define PYT_W 340
#define PYT_H 204

int widok_kafelki(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (stany[z].znany && stany[z].stan != K1_SKLEP_BRAK)
            nr[n++] = z;
    return n;
}

static void kafelek_xy(int i, int32_t *x, int32_t *y)
{
    *x = LEWA_X + (i % 2) * (KAF_W + KAF_ODST);
    *y = KAF_Y + (i / 2) * (KAF_H + KAF_ODST);
}

/* The buttons of the chosen application now: how many into p. */
static int przyciski(struct k1_przycisk *p, int *rodzaj)
{
    const struct sklep_stan *s = wybrana >= 1 && wybrana <= K1_STREFY_MAKS ? &stany[wybrana] : NULL;
    int n = 0;
    if (pytanie) {
        int32_t x = (apl.szer - PYT_W) / 2, y = (apl.wys - PYT_H) / 2;
        p[n] = (struct k1_przycisk){ x + PYT_W - 20 - 2 * 88 - 8, y + PYT_H - 52, 88, 32, "Anuluj", K1_PRZ_ZWYKLY };
        rodzaj[n++] = W_P_ANULUJ;
        p[n] = (struct k1_przycisk){ x + PYT_W - 20 - 88, y + PYT_H - 52, 88, 32, "Usuń", K1_PRZ_GLOWNY };
        rodzaj[n++] = W_P_USUN;
        return n;
    }
    if (s == NULL)
        return 0;
    if (s->stan == K1_SKLEP_DO_INSTALACJI) {
        p[n] = (struct k1_przycisk){ PRAWA_X, AKCJA_Y, AKCJA_W, AKCJA_H, "Zainstaluj", K1_PRZ_GLOWNY };
        rodzaj[n++] = W_ZAINSTALUJ;
    } else if (s->stan == K1_SKLEP_ZAINSTALOWANA) {
        p[n] = (struct k1_przycisk){ PRAWA_X, AKCJA_Y, AKCJA_W, AKCJA_H, "Otwórz", K1_PRZ_GLOWNY };
        rodzaj[n++] = W_OTWORZ;
        p[n] = (struct k1_przycisk){ PRAWA_X + AKCJA_W + 8, AKCJA_Y, 96, AKCJA_H, "Usuń", K1_PRZ_ZWYKLY };
        rodzaj[n++] = W_USUN;
    }
    return n;
}

int widok_pod(int32_t x, int32_t y)
{
    struct k1_przycisk p[4];
    int rodzaj[4], n = przyciski(p, rodzaj), nr[K1_STREFY_MAKS + 1], k, i;
    i = k1_przycisk_pod(p, n, x, y);
    if (i >= 0)
        return rodzaj[i];
    if (pytanie) {
        int32_t px = (apl.szer - PYT_W) / 2 + 20, py = (apl.wys - PYT_H) / 2 + 104;
        return x >= px && x < px + PYT_W - 40 && y >= py && y < py + 40 ? W_P_DANE : -1;
    }
    k = widok_kafelki(nr);
    for (i = 0; i < k; i++) {
        int32_t kx, ky;
        kafelek_xy(i, &kx, &ky);
        if (x >= kx && x < kx + KAF_W && y >= ky && y < ky + KAF_H)
            return W_KAFELEK + i;
    }
    return -1;
}

/* An application's icon on a square in its colour (r: its side). */
static void ikona(struct k1_obraz *o, int nr, int32_t x, int32_t y, int32_t r)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    k1_zaokraglony(o, (float)x, (float)y, (float)r, (float)r, (float)r / 4, k1_kolor(z->kolor, 255));
    k1_ikona(o, (enum k1_ikona)z->ikona, (float)x + (float)r * 0.2f, (float)y + (float)r * 0.2f, (float)r * 0.6f,
             k1_kolor(0xffffff, 255));
}

static void srodkiem(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t w, int32_t y, const char *t, uint32_t kolor)
{
    k1_tekst(o, cz, x + (w - k1_tekst_szer(cz, t)) / 2, y, t, kolor, w);
}

/* The state of an application in one word (under its tile). */
static const char *slowo_stanu(const struct sklep_stan *s, char *t, size_t n)
{
    switch (s->stan) {
    case K1_SKLEP_DO_INSTALACJI: return "Do pobrania";
    case K1_SKLEP_CZEKA: snprintf(t, n, "Za %d min", (int)(s->d > 0 ? s->d : 1)); return t;
    case K1_SKLEP_INNA_BAZA: return "Czeka na K1";
    case K1_SKLEP_POBIERA: snprintf(t, n, "Pobieram %d %%", (int)s->d); return t;
    case K1_SKLEP_ZAINSTALOWANA: return "Zainstalowana";
    case K1_SKLEP_USUWA: return "Usuwam…";
    default: return "";
    }
}

static void kafelki(struct k1_obraz *o, const struct k1_motyw *m)
{
    int nr[K1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    char t[32];
    for (int i = 0; i < n; i++) {
        int32_t x, y;
        const char *nazwa = k1_strefa(nr[i])->tytul;
        kafelek_xy(i, &x, &y);
        k1_zaokraglony(o, (float)x, (float)y, KAF_W, KAF_H, 10,
                       k1_kolor(nr[i] == wybrana ? m->zaznaczenie : najechany == W_KAFELEK + i ? m->najechanie : m->pole, 255));
        k1_obrys(o, (float)x, (float)y, KAF_W, KAF_H, 10, 1, k1_kolor(m->linia, 255));
        ikona(o, nr[i], x + 30, y + 16, 48);
        srodkiem(o, K1_CZ_MALA_MOCNA, x, KAF_W, y + 88, nazwa, k1_kolor(m->tekst, 255));
        srodkiem(o, K1_CZ_MALA, x, KAF_W, y + 106, slowo_stanu(&stany[nr[i]], t, sizeof t),
                 k1_kolor(stany[nr[i]].stan == K1_SKLEP_ZAINSTALOWANA ? m->akcent_tekst : m->tekst3, 255));
        k1_el(K1_EL_KAFELEK, nazwa, x, y, KAF_W, KAF_H, nr[i] == wybrana ? K1_EL_WYBRANY : 0);
    }
}

/* What the catalog's state says, under the tiles (or nothing). */
static const char *o_katalogu(void)
{
    if (!siec && katalog != K1_SKLEP_KAT_DOBRY)
        return "Brak internetu" /* the owner 2026-12-02: just this */;
    return katalog == K1_SKLEP_KAT_SPRAWDZA ? "Sprawdzam Sklep…"
           : katalog == K1_SKLEP_KAT_STARY  ? "Spis Sklepu jest za stary."
           : katalog == K1_SKLEP_KAT_BLAD   ? "Nie udało się sprawdzić Sklepu."
                                            : "";
}

/* Wrapped text (never cut, 0.14.5: the owner saw the description cut) from baseline `y`; the baseline after it. */
struct zawijany {
    struct k1_obraz *o;
    enum k1_cz cz;
    int32_t x, y, w;
    uint32_t kolor;
};

static void linia_tekstu(const char *t, int nr, void *k)
{
    const struct zawijany *z = k;
    k1_tekst(z->o, z->cz, z->x, z->y + nr * LINIA, t, z->kolor, z->w);
}

static int32_t zawiniety(struct k1_obraz *o, enum k1_cz cz, int32_t x, int32_t y, int32_t w, const char *t, uint32_t kolor)
{
    struct zawijany z = { o, cz, x, y, w, kolor };
    return y + k1_zawin(t, w, cz, linia_tekstu, &z) * LINIA;
}

/* The line under the button: why it cannot be installed now, how much it downloads, where it is. */
static const char *pod_przyciskiem(const struct sklep_stan *s, const struct k1_strefa_opis *z, char *t, size_t n)
{
    if (s->blad)
        return s->blad == K1_SKLEP_BL_MIEJSCE ? "Za mało miejsca na dysku. Zwolnij miejsce i spróbuj znowu."
               : s->blad == K1_SKLEP_BL_OBRAZ ? "Obraz był uszkodzony, więc K1 go usunął. Zainstaluj ją znowu."
                                              : "Pobieranie nie udało się. Spróbuj znowu.";
    switch (s->stan) {
    case K1_SKLEP_DO_INSTALACJI:
        if (z->paczka_mib > 0)
            snprintf(t, n, "Teraz %d MB, przy pierwszym otwarciu ok. %u MB", (int)s->mib, z->paczka_mib);
        else
            snprintf(t, n, "Pobierze ok. %d MB", (int)s->mib);
        return t;
    case K1_SKLEP_CZEKA:
        snprintf(t, n, "Gotowa za %d min (nowe aplikacje czekają 20 minut, dla bezpieczeństwa)", (int)(s->d > 0 ? s->d : 1));
        return t;
    case K1_SKLEP_INNA_BAZA: return "Potrzebna nowsza wersja K1. Zaktualizuj K1 w Ustawieniach → Aktualizacje.";
    case K1_SKLEP_POBIERA: return "Możesz zamknąć to okno, pobieranie trwa dalej.";
    case K1_SKLEP_ZAINSTALOWANA: return "Zainstalowana. Jest też w menu Start i na pasku.";
    default: return "";
    }
}

/* What can be done now — always at AKCJA_Y: the muted "Zainstaluj" (the clickable buttons: przyciski), the download's bar,
 * "Usuwam…" — and the line under it; the y under all. */
static int32_t akcja(struct k1_obraz *o, const struct k1_motyw *m, const struct sklep_stan *s, const struct k1_strefa_opis *z)
{
    char t[128];
    const char *pod;
    if (s->stan == K1_SKLEP_CZEKA || s->stan == K1_SKLEP_INNA_BAZA) {
        struct k1_przycisk p = { PRAWA_X, AKCJA_Y, AKCJA_W, AKCJA_H, "Zainstaluj", K1_PRZ_GLOWNY };
        k1_przycisk(o, m, &p, K1_CZ_MALA_MOCNA, 0, 0);
    } else if (s->stan == K1_SKLEP_POBIERA) {
        k1_zaokraglony(o, PRAWA_X, AKCJA_Y + 14, AKCJA_W, 8, 4, k1_kolor(m->zaznaczenie, 255));
        k1_zaokraglony(o, PRAWA_X, AKCJA_Y + 14, (float)AKCJA_W * (float)s->d / 100.0f, 8, 4, k1_kolor(m->akcent, 255));
        snprintf(t, sizeof t, "Pobieram… %d %%", (int)s->d);
        k1_tekst(o, K1_CZ_MALA_MOCNA, PRAWA_X + AKCJA_W + 16, AKCJA_Y + 23, t, k1_kolor(m->tekst2, 255), 0);
        k1_el(K1_EL_ZMIENNE, "Postęp pobierania", PRAWA_X, AKCJA_Y, PRAWA_W, AKCJA_H, 0);
    } else if (s->stan == K1_SKLEP_USUWA) {
        k1_tekst(o, K1_CZ_MALA_MOCNA, PRAWA_X, AKCJA_Y + 23, "Usuwam…", k1_kolor(m->tekst2, 255), 0);
    }
    pod = pod_przyciskiem(s, z, t, sizeof t);
    if (!pod[0])
        return AKCJA_Y + AKCJA_H + 4;
    return zawiniety(o, K1_CZ_MALA, PRAWA_X, AKCJA_Y + AKCJA_H + 22, PRAWA_W, pod,
                     k1_kolor(s->blad ? m->akcent_tekst : m->tekst3, 255)) - LINIA + 4;
}

/* A heading and its wrapped text in a column; the baseline after it. */
static int32_t fakt(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int32_t w, const char *naglowek,
                    const char *t)
{
    k1_tekst(o, K1_CZ_MALA_MOCNA, x, y, naglowek, k1_kolor(m->tekst, 255), w);
    return zawiniety(o, K1_CZ_MALA, x, y + LINIA, w, t, k1_kolor(m->tekst2, 255));
}

static void szczegoly(struct k1_obraz *o, const struct k1_motyw *m)
{
    const struct k1_strefa_opis *z = k1_strefa(wybrana);
    const char *zgody[8];
    char dostep[160] = "", pam[64];
    int32_t y, y2, kol = (PRAWA_W - 24) / 2;
    int n = k1_zgody_slowa(wybrana, zgody, 7);
    ikona(o, wybrana, PRAWA_X, 64, 64);
    k1_tekst(o, K1_CZ_TYTUL, PRAWA_X + 80, 92, z->tytul, k1_kolor(m->tekst, 255), PRAWA_W - 80);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X + 80, 116, z->menu, k1_kolor(m->tekst3, 255), PRAWA_W - 80);
    y = akcja(o, m, &stany[wybrana], z);
    k1_prostokat(o, PRAWA_X, y + 8, PRAWA_W, 1, k1_kolor(m->linia, 255));
    y = zawiniety(o, K1_CZ_MALA, PRAWA_X, y + 36, PRAWA_W, z->opis, k1_kolor(m->tekst2, 255)) + 18;
    for (int i = 0; i < n; i++)
        snprintf(dostep + strlen(dostep), sizeof dostep - strlen(dostep), "%s%s", i ? ", " : "", zgody[i]);
    y2 = fakt(o, m, PRAWA_X, y, kol, "Ma dostęp do", n ? dostep : "niczego poza swoim oknem");
    y = fakt(o, m, PRAWA_X + kol + 24, y, kol, "Nie ma dostępu do",
             "Twoich plików (tylko tych, które sam jej dasz), kamery, ekranu");
    y = (y > y2 ? y : y2) + 14;
    fakt(o, m, PRAWA_X, y, kol, "Po zamknięciu",
         z->trwalosc == K1_STALA ? "pamięta logowanie i ustawienia" : "zapomina wszystko");
    snprintf(pam, sizeof pam, "%u MB, więcej, gdy jest wolna", z->pamiec_mib);
    fakt(o, m, PRAWA_X + kol + 24, y, kol, "Pamięć na start", pam);
}

/* No application chosen — the Sklep has none to show yet (no catalog: no network, or the first check still to come) */
static void pusto(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t w = apl.szer - PRAWA_X - 24; /* as the reference screenshots (testy/wzorce/sklep-*) */
    k1_tekst(o, K1_CZ_TYTUL, PRAWA_X, 90, "Aplikacje w osobnych maszynach", k1_kolor(m->tekst, 255), w);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 124, "Aplikacje pojawią się tutaj, gdy K1 sprawdzi Sklep", k1_kolor(m->tekst2, 255), w);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 144, "(potrzebny internet).", k1_kolor(m->tekst2, 255), w);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 166, "Każda aplikacja działa w osobnej maszynie i ma dostęp tylko do tego,",
             k1_kolor(m->tekst3, 255), w);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 186, "co pokazuje Sklep.", k1_kolor(m->tekst3, 255), w);
}

static void okienko_pytania(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t x = (apl.szer - PYT_W) / 2, y = (apl.wys - PYT_H) / 2;
    char t[96];
    k1_zaokraglony(o, 1, K1_OKNO_TYTUL, (float)apl.szer - 2, (float)(apl.wys - K1_OKNO_TYTUL) - 1, 0, k1_kolor(0x000000, 64));
    k1_cien(o, (float)x, (float)y, PYT_W, PYT_H, 12, 4, 16, 60);
    k1_zaokraglony(o, (float)x, (float)y, PYT_W, PYT_H, 12, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)x, (float)y, PYT_W, PYT_H, 12, 1, k1_kolor(m->linia, 255));
    snprintf(t, sizeof t, "Usunąć aplikację %s?", k1_strefa(wybrana)->tytul);
    k1_tekst(o, K1_CZ_TEKST_MOCNA, x + 20, y + 34, t, k1_kolor(m->tekst, 255), PYT_W - 40);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 62, "Zniknie z menu Start i z paska.", k1_kolor(m->tekst2, 255), 0);
    snprintf(t, sizeof t, "Zwolni się ok. %d MB.", (int)stany[wybrana].mib);
    k1_tekst(o, K1_CZ_MALA, x + 20, y + 82, t, k1_kolor(m->tekst2, 255), 0);
    if (z_danymi)
        k1_zaokraglony(o, (float)x + 20, (float)y + 110, 16, 16, 4, k1_kolor(m->akcent, 255));
    k1_obrys(o, (float)x + 20, (float)y + 110, 16, 16, 4, 1, k1_kolor(z_danymi ? m->akcent : m->tekst3, 255));
    if (z_danymi)
        k1_kreska(o, (float)x + 24, (float)y + 118, (float)x + 27, (float)y + 121, 1.6f, k1_kolor(m->na_akcencie, 255)),
            k1_kreska(o, (float)x + 27, (float)y + 121, (float)x + 32, (float)y + 114, 1.6f, k1_kolor(m->na_akcencie, 255));
    k1_tekst(o, K1_CZ_MALA, x + 46, y + 123, "Usuń też dane aplikacji", k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, x + 46, y + 142, "(logowanie i ustawienia)", k1_kolor(m->tekst3, 255), 0);
    k1_el(K1_EL_PRZYCISK, "Usuń też dane aplikacji", x + 20, y + 104, PYT_W - 40, 40, z_danymi ? K1_EL_WYBRANY : 0);
}

void widok_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct k1_przycisk p[4];
    int rodzaj[4], n;
    k1_tekst(o, K1_CZ_TYTUL, LEWA_X, 76, "Sklep", k1_kolor(m->tekst, 255), 0);
    kafelki(o, m);
    k1_tekst(o, K1_CZ_MALA, LEWA_X, apl.wys - 20, o_katalogu(), k1_kolor(m->tekst3, 255), KRESKA_X - LEWA_X - 8);
    k1_prostokat(o, KRESKA_X, K1_OKNO_TYTUL, 1, apl.wys - K1_OKNO_TYTUL - 12, k1_kolor(m->linia, 255));
    if (wybrana >= 1 && wybrana <= K1_STREFY_MAKS && stany[wybrana].znany && stany[wybrana].stan != K1_SKLEP_BRAK)
        szczegoly(o, m);
    else
        pusto(o, m);
    if (pytanie)
        okienko_pytania(o, m);
    n = przyciski(p, rodzaj);
    for (int i = 0; i < n; i++)
        k1_przycisk(o, m, &p[i], K1_CZ_MALA_MOCNA, najechany == rodzaj[i], 1);
}
