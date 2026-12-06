/* K1 Muzyka — the library on the screen (0.17.5, ADR 0084): the heading ("Biblioteka", how much music, "Otwórz…"), the
 * names of the columns and the list — an album's heading (its name, its performer and year) above its tracks (number,
 * title, performer, the quality badge, length), in the library's order (kolejnosc.c). A click on a track plays it; on an
 * album's heading — its first track. The list scrolls (the wheel, two fingers, PageUp / PageDown) and is drawn into its
 * own part of the window only (a view of the window's picture: nothing spills over the heading or the player). Rows are
 * described for the tests by their place ("utwór 3", "album 1") — never by a name from a file. Part of Muzyka (muzyka.h). */
#include <stdio.h>

#include "k1_liczba.h"
#include "k1_opis_klient.h"
#include "muzyka.h"

#define LEWY 32
#define KOL_NR LEWY
#define KOL_TYTUL 72
#define KOL_WYKONAWCA 456
#define KOL_JAKOSC 680
#define PRAWY (SZER - 32)

static int32_t przesuniecie, reszta; /* px the list is scrolled by; parts of a notch */
static int nad = -1;                 /* the row under the pointer (an index of kolejnosc; album: -2 - index) */
static int nad_otworz;
static struct k1_przycisk otworz_b;

/* The rows: for each track (k) its album's heading first when the album changes. Calls `f` for each row with its top
 * (list coordinates) and returns the height of them all. */
static int32_t wiersze(void (*f)(int k, int album, int32_t y, void *d), void *d)
{
    int32_t y = 0;
    for (int k = 0; k < n_utworow; k++) {
        if (k == 0 || !muz_ten_sam_album(&utwory[kolejnosc[k - 1]], &utwory[kolejnosc[k]])) {
            if (f != NULL)
                f(k, 1, y, d);
            y += ALBUM_H;
        }
        if (f != NULL)
            f(k, 0, y, d);
        y += WIERSZ_H;
    }
    return y + 8;
}

static void ogranicz(void)
{
    int32_t maks = wiersze(NULL, NULL) - LISTA_H;
    if (przesuniecie > maks)
        przesuniecie = maks;
    if (przesuniecie < 0)
        przesuniecie = 0;
}

struct rys {
    struct k1_obraz *o;
    const struct k1_motyw *m;
};

static void album(struct rys *r, int k, int32_t y)
{
    const struct utwor *u = &utwory[kolejnosc[k]];
    const struct k1_motyw *m = r->m;
    char t[2 * K1_MUZ_TEKST + 16], nazwa[16];
    if (k > 0)
        k1_prostokat(r->o, LEWY, y + 4, PRAWY - LEWY, 1, k1_kolor(m->linia, 255));
    if (nad == -2 - k)
        k1_zaokraglony(r->o, LEWY - 12, (float)y + 8, PRAWY - LEWY + 24, ALBUM_H - 10, 8, k1_kolor(m->najechanie, 255));
    k1_tekst(r->o, K1_CZ_TEKST_MOCNA, LEWY, y + 30, muz_album(u), k1_kolor(m->tekst, 255), PRAWY - LEWY);
    if (u->o.rok > 0)
        snprintf(t, sizeof t, "%s  ·  %d", muz_wykonawca(u), u->o.rok);
    else
        snprintf(t, sizeof t, "%s", muz_wykonawca(u));
    k1_tekst(r->o, K1_CZ_MALA, LEWY, y + 47, t, k1_kolor(m->tekst2, 255), PRAWY - LEWY);
    snprintf(nazwa, sizeof nazwa, "album %d", k + 1);
    if (y >= 0 && y + ALBUM_H <= LISTA_H) /* only what is seen whole */
        k1_el(K1_EL_WIERSZ, nazwa, LEWY - 12, LISTA_Y + y + 8, PRAWY - LEWY + 24, ALBUM_H - 10, 0);
}

static void utwor_wiersz(struct rys *r, int k, int32_t y)
{
    const struct utwor *u = &utwory[kolejnosc[k]];
    const struct k1_motyw *m = r->m;
    int gra = u->id == g_id && g_stan != G_NIC, jakosc = u->stan == U_OPISANY ? k1_muz_jakosc(&u->o) : 0;
    uint32_t tekst = gra ? m->akcent_tekst : m->tekst;
    char t[K1_DOK_NAZWA], czas[16], nazwa[16];
    if (gra || nad == k)
        k1_zaokraglony(r->o, LEWY - 12, (float)y + 2, PRAWY - LEWY + 24, WIERSZ_H - 4, 8,
                       k1_kolor(gra ? m->zaznaczenie : m->najechanie, 255));
    if (gra)
        k1_ikona(r->o, g_stan == G_GRA ? K1_IK_GLOSNIK : K1_IK_GLOSNIK_CICHO, KOL_NR - 2, (float)y + 9, 18,
                 k1_kolor(m->akcent_tekst, 255));
    else if (u->o.nr > 0) {
        snprintf(czas, sizeof czas, "%d", u->o.nr);
        k1_tekst(r->o, K1_CZ_MALA, KOL_NR, y + 23, czas, k1_kolor(m->tekst3, 255), 0);
    }
    k1_tekst(r->o, gra ? K1_CZ_TEKST_MOCNA : K1_CZ_TEKST, KOL_TYTUL, y + 23, muz_tytul(u, t, sizeof t),
             k1_kolor(u->stan == U_BLAD ? m->tekst3 : tekst, 255), KOL_WYKONAWCA - KOL_TYTUL - 20);
    k1_tekst(r->o, K1_CZ_MALA, KOL_WYKONAWCA, y + 23, muz_wykonawca(u), k1_kolor(m->tekst2, 255),
             KOL_JAKOSC - KOL_WYKONAWCA - 20);
    if (jakosc != K1_MUZ_JAKOSC_BRAK)
        odznaka(r->o, m, KOL_JAKOSC, y + 8, jakosc, 1);
    if (u->stan == U_BLAD)
        snprintf(czas, sizeof czas, "–");
    else
        k1_muz_czas(u->o.ms, czas, sizeof czas);
    k1_tekst(r->o, K1_CZ_MALA, PRAWY - k1_tekst_szer(K1_CZ_MALA, czas), y + 23, czas, k1_kolor(m->tekst2, 255), 0);
    snprintf(nazwa, sizeof nazwa, "utwór %d", k + 1);
    if (y >= 0 && y + WIERSZ_H <= LISTA_H)
        k1_el(K1_EL_WIERSZ, nazwa, LEWY - 12, LISTA_Y + y + 2, PRAWY - LEWY + 24, WIERSZ_H - 4, gra ? K1_EL_WYBRANY : 0);
}

static void rysuj_wiersz(int k, int czy_album, int32_t y, void *d)
{
    y -= przesuniecie;
    if (y + ALBUM_H < 0 || y > LISTA_H) /* not seen (and not described: the tests scroll to it) */
        return;
    if (czy_album)
        album(d, k, y);
    else
        utwor_wiersz(d, k, y);
}

static void pusta(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const linie[] = { "Skopiuj pliki MP3, FLAC, WAV albo Ogg Vorbis do folderu Muzyka w Plikach",
                                         "albo otwórz utwór przyciskiem „Otwórz…” (Ctrl+O)." };
    const char *tytul = apl.kanaly[KANAL_SKARBIEC].fd >= 0 ? "Tu będzie Twoja muzyka" : "Muzyka nie ma dostępu do plików";
    int32_t sx = SZER / 2, sy = LISTA_Y + LISTA_H / 2 - 40;
    k1_ikona(o, K1_IK_MUZYKA, (float)sx - 24, (float)sy - 56, 48, k1_kolor(m->tekst3, 255));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, sx - k1_tekst_szer(K1_CZ_TEKST_MOCNA, tytul) / 2, sy + 20, tytul,
             k1_kolor(m->tekst, 255), 0);
    for (int i = 0; i < 2; i++)
        k1_tekst(o, K1_CZ_MALA, sx - k1_tekst_szer(K1_CZ_MALA, linie[i]) / 2, sy + 48 + 20 * i, linie[i],
                 k1_kolor(m->tekst2, 255), 0);
}

/* "12 utworów · 3 albumy · 54 min" */
static void podsumowanie(char *t, size_t n)
{
    int albumy = 0;
    uint64_t ms = 0;
    for (int k = 0; k < n_utworow; k++) {
        albumy += k == 0 || !muz_ten_sam_album(&utwory[kolejnosc[k - 1]], &utwory[kolejnosc[k]]);
        ms += utwory[kolejnosc[k]].o.ms;
    }
    if (ms >= 3600000)
        snprintf(t, n, "%d %s  ·  %d %s  ·  %d h %d min", n_utworow, k1_odmiana(n_utworow, "utwór", "utwory", "utworów"),
                 albumy, k1_odmiana(albumy, "album", "albumy", "albumów"), (int)(ms / 3600000), (int)(ms / 60000 % 60));
    else if (ms >= 60000)
        snprintf(t, n, "%d %s  ·  %d %s  ·  %d min", n_utworow, k1_odmiana(n_utworow, "utwór", "utwory", "utworów"),
                 albumy, k1_odmiana(albumy, "album", "albumy", "albumów"), (int)((ms + 30000) / 60000));
    else /* less than a minute of music: its seconds, not "0 min" */
        snprintf(t, n, "%d %s  ·  %d %s  ·  %d s", n_utworow, k1_odmiana(n_utworow, "utwór", "utwory", "utworów"),
                 albumy, k1_odmiana(albumy, "album", "albumy", "albumów"), (int)((ms + 500) / 1000));
}

static void naglowek(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const kolumny[] = { "#", "Tytuł", "Wykonawca", "Jakość" };
    static const int32_t x[] = { KOL_NR, KOL_TYTUL, KOL_WYKONAWCA, KOL_JAKOSC };
    char t[96];
    int32_t w = k1_tekst(o, K1_CZ_TYTUL, LEWY, NAGLOWEK_Y + 42, "Biblioteka", k1_kolor(m->tekst, 255), 0);
    if (n_utworow > 0) {
        podsumowanie(t, sizeof t);
        k1_tekst(o, K1_CZ_MALA, LEWY + w + 16, NAGLOWEK_Y + 41, t, k1_kolor(m->tekst2, 255), 0);
        k1_el(K1_EL_ZMIENNE, "podsumowanie", LEWY + w + 16, NAGLOWEK_Y + 26, 300, 20, 0);
        for (int i = 0; i < 4; i++)
            k1_tekst(o, K1_CZ_MALA_MOCNA, x[i], KOLUMNY_Y + 18, kolumny[i], k1_kolor(m->tekst3, 255), 0);
        k1_tekst(o, K1_CZ_MALA_MOCNA, PRAWY - k1_tekst_szer(K1_CZ_MALA_MOCNA, "Czas"), KOLUMNY_Y + 18, "Czas",
                 k1_kolor(m->tekst3, 255), 0);
        k1_prostokat(o, LEWY - 12, LISTA_Y - 1, PRAWY - LEWY + 24, 1, k1_kolor(m->linia, 255));
    }
    otworz_b = (struct k1_przycisk){ PRAWY - k1_tekst_szer(K1_CZ_MALA_MOCNA, "Otwórz…") - 32, NAGLOWEK_Y + 16, 0, 36,
                                     "Otwórz…", K1_PRZ_ZWYKLY };
    otworz_b.w = PRAWY - otworz_b.x;
    k1_przycisk(o, m, &otworz_b, K1_CZ_MALA_MOCNA, nad_otworz, apl.kanaly[KANAL_SKARBIEC].fd >= 0);
}

void lista_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    struct k1_obraz w = { o->px + (size_t)LISTA_Y * o->krok, o->szer, LISTA_H, o->krok };
    struct rys r = { &w, m };
    ogranicz();
    naglowek(o, m);
    if (n_utworow == 0) {
        pusta(o, m);
        return;
    }
    wiersze(rysuj_wiersz, &r);
}

struct trafienie {
    int32_t y;
    int k;
};

static void traf(int k, int czy_album, int32_t y, void *d)
{
    struct trafienie *t = d;
    if (t->y >= y && t->y < y + (czy_album ? ALBUM_H : WIERSZ_H))
        t->k = czy_album ? -2 - k : k;
}

int lista_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    struct trafienie t = { y - LISTA_Y + przesuniecie, -1 };
    int o = rodzaj != K1_WSK_WYJSCIE && k1_przycisk_pod(&otworz_b, 1, x, y) == 0;
    if (rodzaj != K1_WSK_WYJSCIE && y >= LISTA_Y && y < ODTW_Y && x >= LEWY - 12 && x < PRAWY + 12)
        wiersze(traf, &t);
    if (t.k != nad || o != nad_otworz) {
        nad = t.k;
        nad_otworz = o;
        k1_apl_odswiez(&apl);
    }
    if (rodzaj != K1_WSK_PUSZCZENIE || przycisk != K1_PRZYCISK_LEWY)
        return o || t.k != -1;
    if (o)
        wybierz();
    else if (t.k >= 0)
        graj(utwory[kolejnosc[t.k]].id);
    else if (t.k <= -2)
        graj(utwory[kolejnosc[-2 - t.k]].id);
    return o || t.k != -1;
}

void lista_przewin(int32_t dy)
{
    przesuniecie += k1_przewin_wiersze(&reszta, dy) * WIERSZ_H;
    ogranicz();
    k1_apl_odswiez(&apl);
}

struct szukaj {
    int k;
    int32_t y;
};

static void znajdz(int k, int czy_album, int32_t y, void *d)
{
    struct szukaj *s = d;
    if (k == s->k && !czy_album)
        s->y = y;
}

void lista_pokaz(uint32_t id)
{
    struct szukaj s = { pozycja_utworu(id), -1 };
    if (s.k < 0)
        return;
    wiersze(znajdz, &s);
    if (s.y < przesuniecie + ALBUM_H)
        przesuniecie = s.y - ALBUM_H;
    else if (s.y + WIERSZ_H > przesuniecie + LISTA_H)
        przesuniecie = s.y + WIERSZ_H - LISTA_H;
    ogranicz();
}
