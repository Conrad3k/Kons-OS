/* K1 Sklep — the look (the owner's D2: sketch B "Kafelki", 2026-11-29): on the left the title and the tiles of the
 * applications (two columns, 108 × 116: the icon in the application's colour, the name, the size), a hairline, on the
 * right the details of the chosen one — its icon, name and size, what can be done now (Zainstaluj, the waiting, the
 * download's percent, Otwórz and Usuń), what went wrong, its description, what it has access to and what not (the words of
 * K1_ZGODY), the memory at start, whether it remembers. Over all, when asked: "Usunąć …?" with the box "Usuń też dane
 * aplikacji" (D3: A — off). The layout is only here: drawing and clicks take the same rectangles (widok_pod). */
#include <stdio.h>
#include <string.h>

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
#define AKCJA_Y 124
#define PYT_W 340
#define PYT_H 204

static const char *const zgoda_slowa[] = {
#define X_SLOWO(n, bit, slowo) [bit] = slowo,
    K1_ZGODY(X_SLOWO)
#undef X_SLOWO
};

int widok_kafelki(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (stany[z].znany && stany[z].stan != K1_SKLEP_BRAK)
            nr[n++] = z;
    nr[n++] = WKROTCE; /* k1: tymczasowe — usunąć w 0.14.0 krok 3 (Discord's own row) */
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
        p[n] = (struct k1_przycisk){ PRAWA_X + 80, AKCJA_Y, 112, 32, "Zainstaluj", K1_PRZ_GLOWNY };
        rodzaj[n++] = W_ZAINSTALUJ;
    } else if (s->stan == K1_SKLEP_ZAINSTALOWANA) {
        p[n] = (struct k1_przycisk){ PRAWA_X + 80, AKCJA_Y, 96, 32, "Otwórz", K1_PRZ_GLOWNY };
        rodzaj[n++] = W_OTWORZ;
        p[n] = (struct k1_przycisk){ PRAWA_X + 184, AKCJA_Y, 88, 32, "Usuń", K1_PRZ_ZWYKLY };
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

static void kafelki(struct k1_obraz *o, const struct k1_motyw *m)
{
    int nr[K1_STREFY_MAKS + 1], n = widok_kafelki(nr);
    char t[32];
    for (int i = 0; i < n; i++) {
        int32_t x, y;
        int wkrotce = nr[i] == WKROTCE;
        const char *nazwa = wkrotce ? "Wkrótce" : k1_strefa(nr[i])->tytul;
        kafelek_xy(i, &x, &y);
        k1_zaokraglony(o, (float)x, (float)y, KAF_W, KAF_H, 10,
                       k1_kolor(nr[i] == wybrana ? m->zaznaczenie : najechany == W_KAFELEK + i ? m->najechanie : m->pole, 255));
        k1_obrys(o, (float)x, (float)y, KAF_W, KAF_H, 10, 1, k1_kolor(m->linia, 255));
        if (wkrotce) {
            k1_obrys(o, (float)x + 30, (float)y + 16, 48, 48, 12, 1, k1_kolor(m->linia, 255));
            srodkiem(o, K1_CZ_TEKST_MOCNA, x, KAF_W, y + 46, "…", k1_kolor(m->tekst3, 255));
        } else {
            ikona(o, nr[i], x + 30, y + 16, 48);
        }
        srodkiem(o, K1_CZ_MALA_MOCNA, x, KAF_W, y + 88, nazwa, k1_kolor(wkrotce ? m->tekst3 : m->tekst, 255));
        snprintf(t, sizeof t, "%d MB", (int)(wkrotce ? 0 : stany[nr[i]].mib));
        if (!wkrotce)
            srodkiem(o, K1_CZ_MALA, x, KAF_W, y + 106, t, k1_kolor(m->tekst3, 255));
        k1_el(K1_EL_KAFELEK, nazwa, x, y, KAF_W, KAF_H, nr[i] == wybrana ? K1_EL_WYBRANY : 0);
    }
}

/* What the catalog's state says, under the tiles (or nothing). */
static const char *o_katalogu(void)
{
    if (!siec && katalog != K1_SKLEP_KAT_DOBRY)
        return "Bez internetu — sprawdzę Sklep później.";
    return katalog == K1_SKLEP_KAT_SPRAWDZA ? "Sprawdzam Sklep…"
           : katalog == K1_SKLEP_KAT_STARY  ? "Spis Sklepu jest za stary."
           : katalog == K1_SKLEP_KAT_BLAD   ? "Nie udało się sprawdzić Sklepu."
                                            : "";
}

/* The line of what can be done now (no button) and of what went wrong; the next y. */
static int32_t akcja(struct k1_obraz *o, const struct k1_motyw *m, const struct sklep_stan *s)
{
    int32_t x = PRAWA_X + 80;
    char t[96];
    const char *gora = NULL, *dol = NULL;
    if (s->stan == K1_SKLEP_CZEKA) {
        snprintf(t, sizeof t, "Do instalacji za %d min", (int)(s->d > 0 ? s->d : 1));
        gora = t, dol = "Nowe obrazy czekają 20 minut — dla bezpieczeństwa.";
    } else if (s->stan == K1_SKLEP_INNA_BAZA) {
        gora = "Potrzebna nowsza wersja K1", dol = "Zaktualizuj K1 w Ustawieniach → Aktualizacje.";
    } else if (s->stan == K1_SKLEP_USUWA) {
        gora = "Usuwam…";
    } else if (s->stan == K1_SKLEP_POBIERA) {
        snprintf(t, sizeof t, "Pobieram… %d %%", (int)s->d);
        k1_tekst(o, K1_CZ_MALA_MOCNA, x, AKCJA_Y + 14, t, k1_kolor(m->tekst2, 255), 0);
        k1_zaokraglony(o, (float)x, AKCJA_Y + 24, 200, 6, 3, k1_kolor(m->zaznaczenie, 255));
        k1_zaokraglony(o, (float)x, AKCJA_Y + 24, 2.0f * (float)s->d, 6, 3, k1_kolor(m->akcent, 255));
        k1_el(K1_EL_ZMIENNE, "Postęp pobierania", x, AKCJA_Y, 200, 32, 0);
    }
    if (gora != NULL)
        k1_tekst(o, K1_CZ_MALA_MOCNA, x, AKCJA_Y + 14, gora, k1_kolor(m->tekst2, 255), 0);
    if (dol != NULL)
        k1_tekst(o, K1_CZ_MALA, x, AKCJA_Y + 32, dol, k1_kolor(m->tekst3, 255), apl.szer - x - 24);
    if (s->blad) {
        snprintf(t, sizeof t, "%s",
                 s->blad == K1_SKLEP_BL_MIEJSCE    ? "Za mało miejsca na dysku. Zwolnij miejsce i spróbuj znowu."
                 : s->blad == K1_SKLEP_BL_OBRAZ    ? "Obraz był uszkodzony, więc K1 go usunął. Zainstaluj ją znowu."
                                                   : "Pobieranie nie udało się. Spróbuj znowu.");
        k1_tekst(o, K1_CZ_MALA, PRAWA_X, AKCJA_Y + 60, t, k1_kolor(m->akcent_tekst, 255), apl.szer - PRAWA_X - 24);
    }
    return AKCJA_Y + 76;
}

/* A heading and its lines (a dot before each when `kropki`); the next y. */
static int32_t sekcja(struct k1_obraz *o, const struct k1_motyw *m, int32_t y, const char *naglowek, const char *const *t,
                      int n, int kropki)
{
    k1_tekst(o, K1_CZ_MALA_MOCNA, PRAWA_X, y, naglowek, k1_kolor(m->tekst, 255), 0);
    for (int i = 0; i < n; i++) {
        y += 22;
        if (kropki)
            k1_kolo(o, PRAWA_X + 5, (float)y - 4, 3, k1_kolor(m->akcent, 255));
        k1_tekst(o, K1_CZ_MALA, PRAWA_X + 16, y, t[i], k1_kolor(m->tekst2, 255), apl.szer - PRAWA_X - 40);
    }
    return y + 34;
}

static void szczegoly(struct k1_obraz *o, const struct k1_motyw *m)
{
    const struct k1_strefa_opis *z = k1_strefa(wybrana);
    const struct sklep_stan *s = &stany[wybrana];
    const char *zgody[8], *t[1];
    char pam[64], rozm[48];
    int n = 0;
    int32_t y;
    ikona(o, wybrana, PRAWA_X, 64, 64);
    k1_tekst(o, K1_CZ_TYTUL, PRAWA_X + 80, 90, z->tytul, k1_kolor(m->tekst, 255), apl.szer - PRAWA_X - 104);
    snprintf(rozm, sizeof rozm, "ok. %d MB na dysku", (int)s->mib);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X + 80, 112, rozm, k1_kolor(m->tekst3, 255), 0);
    y = akcja(o, m, s);
    if (z->opis[0])
        k1_tekst(o, K1_CZ_MALA, PRAWA_X, y, z->opis, k1_kolor(m->tekst2, 255), apl.szer - PRAWA_X - 24);
    y += 34;
    for (unsigned b = 0; b < sizeof zgoda_slowa / sizeof zgoda_slowa[0]; b++)
        if (zgoda_slowa[b] != NULL && (z->zgody >> b & 1u))
            zgody[n++] = zgoda_slowa[b];
    if (n == 0)
        zgody[n++] = "niczego poza swoim oknem";
    y = sekcja(o, m, y, "Ma dostęp do", zgody, n, 1);
    t[0] = "Twoich plików (tylko tych, które sam jej dasz), kamery, ekranu";
    y = sekcja(o, m, y, "Nie ma dostępu do", t, 1, 0);
    snprintf(pam, sizeof pam, "%u MB, więcej — gdy jest wolna", z->pamiec_mib);
    t[0] = pam;
    y = sekcja(o, m, y, "Pamięć na start", t, 1, 0);
    t[0] = z->trwalosc == K1_STALA ? "pamięta logowanie i ustawienia" : "zapomina wszystko";
    sekcja(o, m, y, "Po zamknięciu", t, 1, 0);
}

static void wkrotce(struct k1_obraz *o, const struct k1_motyw *m)
{
    k1_tekst(o, K1_CZ_TYTUL, PRAWA_X, 90, "Wkrótce: Discord", k1_kolor(m->tekst, 255), 0);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 124, "Pierwsza aplikacja Sklepu przyjdzie z aktualizacją K1.", k1_kolor(m->tekst2, 255),
             apl.szer - PRAWA_X - 24);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 146, "Każda aplikacja działa w osobnej maszynie i ma dostęp tylko do tego,",
             k1_kolor(m->tekst3, 255), apl.szer - PRAWA_X - 24);
    k1_tekst(o, K1_CZ_MALA, PRAWA_X, 166, "co pokazuje Sklep.", k1_kolor(m->tekst3, 255), apl.szer - PRAWA_X - 24);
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
        wkrotce(o, m);
    if (pytanie)
        okienko_pytania(o, m);
    n = przyciski(p, rodzaj);
    for (int i = 0; i < n; i++)
        k1_przycisk(o, m, &p[i], K1_CZ_MALA_MOCNA, najechany == rodzaj[i], 1);
}
