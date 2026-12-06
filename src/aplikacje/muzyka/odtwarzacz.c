/* K1 Muzyka — the player at the bottom of the window (0.17.5, ADR 0084): on the left the track played (its title, its
 * performer and album), in the middle ⏮ ⏯ ⏭ and the progress bar (what is decoded already shows lighter; a click or a
 * drag moves to that place — within what is decoded), on the right the quality badge of the file and what it is
 * ("FLAC · 24 bity · 96 kHz"). The badge — the owner's wish, as Apple Music shows it: "Lossless" (lossless, 16 bits and
 * more), "Hi-Res Lossless" (24 bits and more above 48 kHz; K1_MUZ_JAKOSCI) — says what the file is, the details too.
 * A message (an error of the track, no sound card) floats above the player. Part of Muzyka (muzyka.h). */
#include <stdio.h>

#include "k1_opis_klient.h"
#include "muzyka.h"

#define SRODEK (SZER / 2)
#define PRZYCISKI_Y (ODTW_Y + 38)
#define KROK 60                           /* from ⏯ to ⏮ and ⏭ */
#define GRAJ_R 22
#define POSTEP_X (SRODEK - 180)
#define POSTEP_W 360
#define POSTEP_Y (ODTW_Y + 80)

enum { B_POPRZEDNI, B_GRAJ, B_NASTEPNY, B_POSTEP, N_B };
static int nad = -1, wcisniety = -1;
static int ciagnie;      /* the progress bar is held */
static int32_t ciagnie_x;

/* ---- the badge ---- */

int32_t odznaka_szer(int jakosc, int mala)
{
    const char *t = k1_muz_jakosc_nazwa(jakosc);
    return t == NULL ? 0 : k1_tekst_szer(mala ? K1_CZ_MALA : K1_CZ_MALA_MOCNA, t) + (mala ? 16 : 20);
}

/* "Hi-Res Lossless" on the accent, "Lossless" outlined — top-left at x, y */
void odznaka(struct k1_obraz *o, const struct k1_motyw *m, int32_t x, int32_t y, int jakosc, int mala)
{
    const char *t = k1_muz_jakosc_nazwa(jakosc);
    int32_t w = odznaka_szer(jakosc, mala), h = mala ? 20 : 24;
    enum k1_cz cz = mala ? K1_CZ_MALA : K1_CZ_MALA_MOCNA;
    if (t == NULL)
        return;
    if (jakosc == K1_MUZ_JAKOSC_HIRES) {
        k1_zaokraglony(o, (float)x, (float)y, (float)w, (float)h, (float)h / 2, k1_kolor(m->akcent, 255));
        k1_tekst(o, cz, x + (mala ? 8 : 10), y + h / 2 + 5, t, k1_kolor(m->na_akcencie, 255), 0);
    } else {
        k1_obrys(o, (float)x + 0.5f, (float)y + 0.5f, (float)w - 1, (float)h - 1, (float)h / 2, 1.0f,
                 k1_kolor(m->tekst2, 160));
        k1_tekst(o, cz, x + (mala ? 8 : 10), y + h / 2 + 5, t, k1_kolor(m->tekst2, 255), 0);
    }
}

/* ---- the buttons ---- */

/* A filled triangle by rows (the tips of each row smoothed by k1_kreska) */
static void trojkat(struct k1_obraz *o, float x0, float y0, float x1, float y1, float x2, float y2, uint32_t kolor)
{
    float gora = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    float dol = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    const float px[3] = { x0, x1, x2 }, py[3] = { y0, y1, y2 };
    for (float y = gora + 0.5f; y < dol; y += 1.0f) {
        float l = 1e9f, p = -1e9f;
        for (int i = 0; i < 3; i++) {
            int j = (i + 1) % 3;
            if ((py[i] <= y && py[j] > y) || (py[j] <= y && py[i] > y)) {
                float x = px[i] + (y - py[i]) * (px[j] - px[i]) / (py[j] - py[i]);
                l = x < l ? x : l;
                p = x > p ? x : p;
            }
        }
        if (p > l)
            k1_kreska(o, l, y, p, y, 1.0f, kolor);
    }
}

static void znak_kroku(struct k1_obraz *o, float cx, float cy, int naprzod, uint32_t kolor)
{
    float s = naprzod ? 1.0f : -1.0f;
    trojkat(o, cx - 6 * s, cy - 8, cx - 6 * s, cy + 8, cx + 5 * s, cy, kolor);
    k1_zaokraglony(o, naprzod ? cx + 5 : cx - 7.5f, cy - 8, 2.5f, 16, 1.0f, kolor);
}

static void przycisk(struct k1_obraz *o, const struct k1_motyw *m, int b, int jest)
{
    float cx = (float)(SRODEK + (b - B_GRAJ) * KROK), cy = PRZYCISKI_Y;
    uint32_t a = jest ? 255 : 90;
    if (b == B_GRAJ) {
        k1_kolo(o, cx, cy, GRAJ_R, k1_kolor(m->akcent, jest ? (nad == b ? 230 : 255) : 90));
        if (g_stan == G_GRA || g_stan == G_LADUJE) {
            k1_zaokraglony(o, cx - 7, cy - 8, 4.5f, 16, 1.5f, k1_kolor(m->na_akcencie, 255));
            k1_zaokraglony(o, cx + 2.5f, cy - 8, 4.5f, 16, 1.5f, k1_kolor(m->na_akcencie, 255));
        } else {
            trojkat(o, cx - 5, cy - 9, cx - 5, cy + 9, cx + 10, cy, k1_kolor(m->na_akcencie, 255));
        }
        k1_el(K1_EL_PRZYCISK, g_stan == G_GRA || g_stan == G_LADUJE ? "Wstrzymaj" : "Odtwórz", (int32_t)cx - GRAJ_R,
              (int32_t)cy - GRAJ_R, 2 * GRAJ_R, 2 * GRAJ_R, jest ? 0 : K1_EL_NIEDOSTEPNY);
        return;
    }
    if (nad == b && jest)
        k1_kolo(o, cx, cy, 18, k1_kolor(m->najechanie, 255));
    znak_kroku(o, cx, cy, b == B_NASTEPNY, k1_kolor(m->tekst, a));
    k1_el(K1_EL_PRZYCISK, b == B_NASTEPNY ? "Następny" : "Poprzedni", (int32_t)cx - 18, (int32_t)cy - 18, 36, 36,
          jest ? 0 : K1_EL_NIEDOSTEPNY);
}

static int dostepny(int b)
{
    switch (b) {
    case B_GRAJ: return n_utworow > 0 && g_stan != G_LADUJE;
    case B_POSTEP: return (g_stan == G_GRA || g_stan == G_PAUZA) && graj_dlugosc() > 0;
    default: return g_id != 0 && pozycja_utworu(g_id) >= 0;
    }
}

/* ---- the progress bar ---- */

static uint64_t ramka_z_x(int32_t x)
{
    double u = (double)(x - POSTEP_X) / POSTEP_W;
    u = u < 0 ? 0 : u > 1 ? 1 : u;
    return (uint64_t)(u * (double)graj_dlugosc());
}

static void postep(struct k1_obraz *o, const struct k1_motyw *m)
{
    uint64_t dl = graj_dlugosc(), poz = ciagnie ? ramka_z_x(ciagnie_x) : graj_pozycja();
    float z = dl > 0 ? (float)((double)graj_zdekodowane() / (double)dl) : 0, p = dl > 0 ? (float)((double)poz / (double)dl) : 0;
    char t[16];
    z = z > 1 ? 1 : z;
    p = p > 1 ? 1 : p;
    k1_zaokraglony(o, POSTEP_X, POSTEP_Y - 2, POSTEP_W, 4, 2, k1_kolor(m->linia, 255));
    if (dl > 0) {
        k1_zaokraglony(o, POSTEP_X, POSTEP_Y - 2, POSTEP_W * z, 4, 2, k1_kolor(m->tekst3, 110));
        k1_zaokraglony(o, POSTEP_X, POSTEP_Y - 2, POSTEP_W * p, 4, 2, k1_kolor(m->akcent, 255));
        if (nad == B_POSTEP || ciagnie)
            k1_kolo(o, POSTEP_X + POSTEP_W * p, POSTEP_Y, 6, k1_kolor(m->akcent, 255));
    }
    k1_muz_czas((uint32_t)(poz / (K1_MUZ_CZESTOTLIWOSC / 1000)), t, sizeof t);
    if (g_id == 0 || dl == 0)
        snprintf(t, sizeof t, "0:00");
    k1_tekst(o, K1_CZ_MALA, POSTEP_X - 14 - k1_tekst_szer(K1_CZ_MALA, t), POSTEP_Y + 5, t, k1_kolor(m->tekst2, 255), 0);
    k1_muz_czas((uint32_t)(dl / (K1_MUZ_CZESTOTLIWOSC / 1000)), t, sizeof t);
    if (g_id == 0 || dl == 0)
        snprintf(t, sizeof t, "0:00");
    k1_tekst(o, K1_CZ_MALA, POSTEP_X + POSTEP_W + 14, POSTEP_Y + 5, t, k1_kolor(m->tekst2, 255), 0);
    k1_el(K1_EL_ZMIENNE, "Postęp", POSTEP_X - 60, POSTEP_Y - 10, POSTEP_W + 120, 20, 0);
}

/* ---- the track ---- */

static void utwor_grany(struct k1_obraz *o, const struct k1_motyw *m)
{
    const struct utwor *u = g_id != 0 ? utwor(g_id) : NULL;
    const struct k1_muz_opis *op = graj_opis();
    char t[K1_DOK_NAZWA], linia[2 * K1_MUZ_TEKST + 8];
    int32_t szer = POSTEP_X - 60 - 24;
    if (u == NULL) {
        k1_tekst(o, K1_CZ_TEKST, 24, ODTW_Y + 46, "Nic nie gra", k1_kolor(m->tekst3, 255), szer);
        return;
    }
    k1_tekst(o, K1_CZ_TEKST_MOCNA, 24, ODTW_Y + 40, muz_tytul(u, t, sizeof t), k1_kolor(m->tekst, 255), szer);
    snprintf(linia, sizeof linia, "%s  ·  %s", muz_wykonawca(u), muz_album(u));
    k1_tekst(o, K1_CZ_MALA, 24, ODTW_Y + 62, linia, k1_kolor(m->tekst2, 255), szer);
    k1_el(K1_EL_ZMIENNE, "utwór", 24, ODTW_Y + 22, szer, 46, 0);
    if (op == NULL && u->stan == U_OPISANY)
        op = &u->o;
    if (op != NULL) {
        int j = k1_muz_jakosc(op);
        int32_t w = odznaka_szer(j, 0), prawy = SZER - 24;
        muz_szczegoly(op, linia, sizeof linia);
        if (w > 0)
            odznaka(o, m, prawy - w, ODTW_Y + 24, j, 0);
        k1_tekst(o, K1_CZ_MALA, prawy - k1_tekst_szer(K1_CZ_MALA, linia), ODTW_Y + 70, linia, k1_kolor(m->tekst2, 255), 0);
        k1_el(K1_EL_ZMIENNE, "jakość", prawy - 220, ODTW_Y + 22, 220, 54, 0);
    }
}

static void wiadomosc(struct k1_obraz *o, const struct k1_motyw *m)
{
    int32_t w;
    if (komunikat == NULL)
        return;
    w = k1_tekst_szer(K1_CZ_MALA, komunikat) + 32;
    k1_cien(o, (float)(SZER - w) / 2, ODTW_Y - 48, (float)w, 32, 16, 2, 8, 40);
    k1_zaokraglony(o, (float)(SZER - w) / 2, ODTW_Y - 48, (float)w, 32, 16, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)(SZER - w) / 2, ODTW_Y - 48, (float)w, 32, 16, 1.0f, k1_kolor(m->linia, 255));
    k1_tekst(o, K1_CZ_MALA, (SZER - w) / 2 + 16, ODTW_Y - 27, komunikat, k1_kolor(m->akcent_tekst, 255), 0);
}

void odtwarzacz_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    wiadomosc(o, m);
    /* the player: a field under the list, the window's rounded corners at the bottom */
    k1_zaokraglony(o, 1, ODTW_Y, SZER - 2, ODTW_H - 1, K1_OKNO_PROMIEN - 1, k1_kolor(m->pole, 255));
    k1_prostokat(o, 1, ODTW_Y, SZER - 2, ODTW_H / 2, k1_kolor(m->pole, 255));
    k1_prostokat(o, 1, ODTW_Y, SZER - 2, 1, k1_kolor(m->linia, 255));
    for (int b = B_POPRZEDNI; b <= B_NASTEPNY; b++)
        przycisk(o, m, b, dostepny(b));
    postep(o, m);
    utwor_grany(o, m);
}

static int pod(int32_t x, int32_t y)
{
    for (int b = B_POPRZEDNI; b <= B_NASTEPNY; b++) {
        int32_t dx = x - (SRODEK + (b - B_GRAJ) * KROK), dy = y - PRZYCISKI_Y, r = b == B_GRAJ ? GRAJ_R : 18;
        if (dx * dx + dy * dy <= r * r)
            return b;
    }
    if (x >= POSTEP_X - 8 && x < POSTEP_X + POSTEP_W + 8 && y >= POSTEP_Y - 10 && y < POSTEP_Y + 10)
        return B_POSTEP;
    return -1;
}

static void wykonaj(int b)
{
    if (!dostepny(b))
        return;
    if (b == B_GRAJ)
        graj_pauza();
    else if (b != B_POSTEP)
        graj_krok(b == B_NASTEPNY ? 1 : -1);
    k1_apl_odswiez(&apl);
}

int odtwarzacz_wskaznik(int rodzaj, int32_t x, int32_t y, int przycisk)
{
    int b = rodzaj == K1_WSK_WYJSCIE ? -1 : pod(x, y);
    if (b != nad) {
        nad = b;
        k1_apl_odswiez(&apl);
    }
    if (ciagnie && rodzaj == K1_WSK_RUCH) {
        ciagnie_x = x;
        k1_apl_odswiez(&apl);
    }
    if (ciagnie && (rodzaj == K1_WSK_WYJSCIE || (rodzaj == K1_WSK_PUSZCZENIE && przycisk == K1_PRZYCISK_LEWY))) {
        ciagnie = 0;
        if (rodzaj == K1_WSK_PUSZCZENIE) /* seeking once, where it was let go: one new stream, not one each move */
            graj_przewin(ramka_z_x(x));
        k1_apl_odswiez(&apl);
        return 1;
    }
    if (przycisk == K1_PRZYCISK_LEWY && rodzaj == K1_WSK_WCISNIECIE) {
        wcisniety = b;
        if (b == B_POSTEP && dostepny(b)) {
            ciagnie = 1;
            ciagnie_x = x;
        }
    } else if (przycisk == K1_PRZYCISK_LEWY && rodzaj == K1_WSK_PUSZCZENIE) {
        if (b >= 0 && b == wcisniety)
            wykonaj(b);
        wcisniety = -1;
    }
    return b >= 0 || y >= ODTW_Y;
}
