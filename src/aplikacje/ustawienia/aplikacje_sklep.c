/* K1 Ustawienia — Aplikacje → "Ze Sklepu" (0.14.0 step 2b, ADR 0066 pkt 6; ADR 0020 pkt 2): every application from the
 * Sklep installed on this computer, a card each (as the sessions of Przeglądarka): its colour and name, what it takes on
 * the disk and what its row in K1 lets it use (only to read: the row sets it, never the image), whether it remembers or
 * forgets when closed (its disk in skarbiec), "Szybka grafika i filmy" (only where the card serves it), "Mikrofon" (0.14.0
 * step 4, ADR 0071: only a row that may hear it; on after installing — the owner's D5) and "Usuń…" —
 * asked on the card, with "Usuń też dane aplikacji" unticked (as in the Sklep: the owner's D3: A). nadzorca keeps the
 * choices (fd 4: SKLEP_STAN, STREFY_STAN, STREFY_GRAFIKA (c: the microphones), POSR_KARTA in; STREFA_TRWALOSC,
 * STREFA_GRAFIKA (b = K1_PRZEL_MIKROFON: the microphone's switch) and
 * URUCHOM_STREFE c = USUN out); a change works from the application's next start. The tabs "Ze Sklepu | Otwieranie
 * plików" are there only while one is installed: without it the section is as before (aplikacje.c). The names are the
 * rows' titles (code, not the user's text). Part of Ustawienia (ustawienia.h). */
#include <stdio.h>
#include <string.h>

#include "k1_kanal.h"
#include "k1_log.h"
#include "k1_posrednik.h"
#include "k1_uslugi.h"
#include "ustawienia.h"

#define KARTA_H 128   /* 0.14.0 step 4: two lines of description (the size; what it may use) */
#define KARTA_KROK 134
#define SEG_PW 184 /* "Pamięta | Zapomina" */
#define SEG_PH 28
#define PRZ_H 26
#define PRZEL_W 36
#define PRZEL_H 20
#define GRAFIKA_NAPIS "Szybka grafika i filmy"
#define MIKROFON_NAPIS "Mikrofon" /* as on the browser's sessions (przegladarka.c) */

static const char *const zgoda_slowa[] = {
#define X_SLOWO(n, bit, slowo) [bit] = slowo,
    K1_ZGODY(X_SLOWO)
#undef X_SLOWO
};

static struct {
    int zainstalowana[K1_STREFY_MAKS + 1];
    int32_t mib[K1_STREFY_MAKS + 1];
    int32_t pamietaja, dysk, dzialaja, grafika, mikrofon; /* STREFY_GRAFIKA a, c */
    int karta; /* POSR_KARTA a == UMIE */
} sa;
static int zakladka; /* 0 "Ze Sklepu", 1 "Otwieranie plików" */
static int pytana, z_danymi, najechany = -1;

void sklep_ust_odbierz(const struct k1_komunikat *k)
{
    if (k->typ == K1_KOM_SKLEP_STAN && k->a >= 1 && k->a <= K1_STREFY_MAKS) {
        int bylo = sa.zainstalowana[k->a];
        sa.zainstalowana[k->a] = k->b == K1_SKLEP_ZAINSTALOWANA;
        sa.mib[k->a] = k->c;
        if (bylo != sa.zainstalowana[k->a])
            k1_log(TAG, "aplikacje: %s %s", k1_strefa(k->a)->tytul, bylo ? "usunięta" : "zainstalowana");
        if (!sa.zainstalowana[k->a] && pytana == k->a)
            pytana = 0;
    } else if (k->typ == K1_KOM_STREFY_STAN) {
        sa.pamietaja = k->a, sa.dysk = k->c, sa.dzialaja = k->d;
    } else if (k->typ == K1_KOM_STREFY_GRAFIKA) {
        sa.grafika = k->a, sa.mikrofon = k->c;
    } else if (k->typ == K1_KOM_POSR_KARTA) {
        sa.karta = k->a == K1_POSR_KARTA_UMIE;
    }
}

/* The installed applications in table order; how many. */
static int zainstalowane(int *nr)
{
    int n = 0;
    for (int z = 1; z <= K1_STREFY_MAKS; z++)
        if (sa.zainstalowana[z])
            nr[n++] = z;
    return n;
}

int sklep_ust_zakladki(void)
{
    int nr[K1_STREFY_MAKS];
    return zainstalowane(nr) > 0;
}

int sklep_ust_pliki(void)
{
    return !sklep_ust_zakladki() || zakladka == 1;
}

static int bit(int32_t b, int nr)
{
    return (b >> (nr - 1)) & 1;
}

static void do_nadzorcy(struct k1_komunikat k)
{
    if (k1_kanal_wyslij(FD_NADZORCA, &k, sizeof k, -1) != 0)
        k1_log(TAG, "aplikacje: prośba do nadzorcy nie wysłana");
}

/* Where everything of card i is: the only layout of the tab. */
enum { P_KARTA, P_SEGMENT, P_USUN, P_GRAFIKA, P_MIKROFON, P_DANE, P_TAK, P_NIE, P_LICZBA };
static void uklad(int i, struct k1_przycisk p[P_LICZBA])
{
    int32_t w = apl.szer - TRESC_X - 24, y = SIEC_Y - 4 + i * KARTA_KROK, d = y + 94;
    p[P_KARTA] = (struct k1_przycisk){ TRESC_X, y, w, KARTA_H, NULL, K1_PRZ_ZWYKLY };
    p[P_SEGMENT] = (struct k1_przycisk){ TRESC_X + w - 16 - SEG_PW, d - 2, SEG_PW, SEG_PH, NULL, K1_PRZ_ZWYKLY };
    p[P_USUN] = (struct k1_przycisk){ TRESC_X + 28, d, 80, PRZ_H, "Usuń…", K1_PRZ_NA_KARCIE };
    p[P_GRAFIKA] = (struct k1_przycisk){ TRESC_X + w - 16 - PRZEL_W, y + 12, PRZEL_W, PRZEL_H, NULL, K1_PRZ_ZWYKLY };
    p[P_MIKROFON] = (struct k1_przycisk){ TRESC_X + w - 16 - PRZEL_W, y + 40, PRZEL_W, PRZEL_H, NULL, K1_PRZ_ZWYKLY };
    p[P_DANE] = (struct k1_przycisk){ TRESC_X + 28, d, 200, PRZ_H, NULL, K1_PRZ_ZWYKLY };
    p[P_TAK] = (struct k1_przycisk){ TRESC_X + w - 16 - 176, d, 84, PRZ_H, "Usuń", K1_PRZ_GLOWNY };
    p[P_NIE] = (struct k1_przycisk){ TRESC_X + w - 16 - 84, d, 84, PRZ_H, "Anuluj", K1_PRZ_ZWYKLY };
}

/* "Ma dostęp do: internetu, głośników." (the line under "Zajmuje ok. 3 MB.") */
static void opis(int nr, char *t, size_t n)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    size_t d = 0;
    int ile = 0;
    for (unsigned b = 0; b < sizeof zgoda_slowa / sizeof zgoda_slowa[0] && d < n; b++)
        if (zgoda_slowa[b] != NULL && (z->zgody >> b & 1u))
            d += (size_t)snprintf(t + d, n - d, "%s%s", ile++ ? ", " : "Ma dostęp do: ", zgoda_slowa[b]);
    if (d < n)
        snprintf(t + d, n - d, "%s", ile ? "." : "Ma dostęp tylko do swojego okna.");
}

static int z_mikrofonem(int nr)
{
    return k1_strefa_moze(k1_strefa(nr), K1_ZGODA_MIKROFON);
}

/* A switch with its label on the left, and its element for the tests (nazwa: "Szybka grafika 7"). */
static void przelacznik(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przycisk *g, const char *napis,
                        const char *nazwa, int wlaczony, int dostepny)
{
    int32_t tw = k1_tekst_szer(K1_CZ_MALA, napis);
    k1_tekst(o, K1_CZ_MALA, g->x - 10 - tw, g->y + 15, napis, k1_kolor(dostepny ? m->tekst2 : m->tekst3, 255), 0);
    k1_przelacznik(o, m, g->x, g->y, dostepny && wlaczony, !dostepny);
    k1_el(K1_EL_PRZYCISK, nazwa, g->x - 10 - tw, g->y, tw + 10 + g->w, g->h,
          (dostepny && wlaczony ? K1_EL_WYBRANY : 0) | (dostepny ? 0 : K1_EL_NIEDOSTEPNY));
}

static void pole_wyboru(struct k1_obraz *o, const struct k1_motyw *m, const struct k1_przycisk *p)
{
    float x = (float)p->x, y = (float)p->y + 5;
    if (z_danymi)
        k1_zaokraglony(o, x, y, 16, 16, 4, k1_kolor(m->akcent, 255)),
            k1_kreska(o, x + 4, y + 8, x + 7, y + 11, 1.6f, k1_kolor(m->na_akcencie, 255)),
            k1_kreska(o, x + 7, y + 11, x + 12, y + 4, 1.6f, k1_kolor(m->na_akcencie, 255));
    k1_obrys(o, x, y, 16, 16, 4, 1, k1_kolor(z_danymi ? m->akcent : m->tekst3, 255));
    k1_tekst(o, K1_CZ_MALA, p->x + 26, p->y + 18, "Usuń też dane aplikacji", k1_kolor(m->tekst, 255), 0);
    k1_el(K1_EL_PRZYCISK, "Usuń też dane aplikacji", p->x, p->y, p->w, p->h, z_danymi ? K1_EL_WYBRANY : 0);
}

static void karta(struct k1_obraz *o, const struct k1_motyw *m, int i, int nr)
{
    static const char *const etykiety[] = { "Pamięta", "Zapomina" };
    struct k1_przycisk p[P_LICZBA];
    const struct k1_przycisk *k = &p[P_KARTA], *s = &p[P_SEGMENT];
    char t[160], el[40];
    uklad(i, p);
    k1_zaokraglony(o, (float)k->x, (float)k->y, (float)k->w, (float)k->h, 10, k1_kolor(m->pole, 255));
    k1_obrys(o, (float)k->x, (float)k->y, (float)k->w, (float)k->h, 10, 1.0f, k1_kolor(m->tekst, 20));
    k1_kolo(o, (float)k->x + 22, (float)k->y + 23, 6, k1_kolor(k1_strefa(nr)->kolor, 255));
    k1_tekst(o, K1_CZ_TEKST_MOCNA, k->x + 38, k->y + 28, k1_strefa(nr)->tytul, k1_kolor(m->tekst, 255), k->w - 260);
    if (pytana == nr) {
        k1_tekst(o, K1_CZ_MALA, k->x + 38, k->y + 50, "Usunąć tę aplikację z komputera?", k1_kolor(m->tekst, 255), 0);
        pole_wyboru(o, m, &p[P_DANE]);
        k1_przycisk(o, m, &p[P_TAK], K1_CZ_MALA_MOCNA, najechany == i * P_LICZBA + P_TAK, 1);
        k1_przycisk(o, m, &p[P_NIE], K1_CZ_MALA, najechany == i * P_LICZBA + P_NIE, 1);
        return;
    }
    snprintf(t, sizeof t, "Zajmuje ok. %d MB.", (int)sa.mib[nr]);
    k1_tekst(o, K1_CZ_MALA, k->x + 38, k->y + 50, t, k1_kolor(m->tekst2, 255), k->w - 54);
    zmienne("Miejsce aplikacji", k->y + 36, 20); /* the MB change with an update */
    opis(nr, t, sizeof t);
    k1_tekst(o, K1_CZ_MALA, k->x + 38, k->y + 72, t, k1_kolor(m->tekst2, 255), k->w - 54);
    k1_przycisk(o, m, &p[P_USUN], K1_CZ_MALA, najechany == i * P_LICZBA + P_USUN, !bit(sa.dzialaja, nr));
    snprintf(el, sizeof el, "Szybka grafika %d", nr);
    przelacznik(o, m, &p[P_GRAFIKA], GRAFIKA_NAPIS, el, bit(sa.grafika, nr), sa.karta);
    if (z_mikrofonem(nr)) { /* 0.14.0 step 4 */
        snprintf(el, sizeof el, "Mikrofon %d", nr);
        przelacznik(o, m, &p[P_MIKROFON], MIKROFON_NAPIS, el, bit(sa.mikrofon, nr), 1);
    }
    k1_segment(o, m, s->x, s->y, s->w, s->h, etykiety, 2, sa.dysk && bit(sa.pamietaja, nr) ? 0 : 1, -1);
    if (!sa.dysk) /* without K1-DANE every application forgets: muted */
        k1_zaokraglony(o, (float)s->x, (float)s->y, (float)s->w, (float)s->h, 8, k1_kolor(m->pole, 130));
}

void sklep_ust_rysuj(struct k1_obraz *o, const struct k1_motyw *m)
{
    static const char *const zakladki[] = { "Ze Sklepu", "Otwieranie plików" };
    int nr[K1_STREFY_MAKS], n = zainstalowane(nr);
    k1_segment(o, m, TRESC_X, ZAKLADKI_Y, ZAKLADKI_W + 60, ZAKLADKI_H, zakladki, 2, zakladka, -1);
    if (zakladka != 0)
        return;
    for (int i = 0; i < n; i++)
        karta(o, m, i, nr[i]);
    k1_tekst(o, K1_CZ_MALA, TRESC_X, apl.wys - 24, "Nowe wersje aplikacji K1 pobiera sam, razem z aktualizacjami K1.",
             k1_kolor(m->tekst3, 255), apl.szer - TRESC_X - 24);
}

/* The card's button under (x, y): card * P_LICZBA + P_*, or -1. */
static int pod(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], n = zainstalowane(nr);
    for (int i = 0; i < n && zakladka == 0; i++) {
        struct k1_przycisk p[P_LICZBA];
        uklad(i, p);
        for (int j = P_SEGMENT; j < P_LICZBA; j++) {
            int pytanie = j == P_DANE || j == P_TAK || j == P_NIE;
            int32_t lewy = j == P_GRAFIKA    ? p[j].x - 10 - k1_tekst_szer(K1_CZ_MALA, GRAFIKA_NAPIS)
                           : j == P_MIKROFON ? p[j].x - 10 - k1_tekst_szer(K1_CZ_MALA, MIKROFON_NAPIS)
                                             : p[j].x;
            if (pytanie != (pytana == nr[i]) || (pytana == nr[i] && j == P_SEGMENT) ||
                (j == P_MIKROFON && !z_mikrofonem(nr[i])))
                continue;
            if (x >= lewy && x < p[j].x + p[j].w && y >= p[j].y && y < p[j].y + p[j].h)
                return i * P_LICZBA + j;
        }
    }
    return -1;
}

int sklep_ust_najechanie(int32_t x, int32_t y)
{
    int b = x < 0 ? -1 : pod(x, y);
    if (b == najechany)
        return 0;
    najechany = b;
    return 1;
}

static void klik_karty(int nr, int j, int32_t x)
{
    struct k1_przycisk p[P_LICZBA];
    switch (j) {
    case P_SEGMENT: {
        int s;
        uklad(0, p);
        s = x < p[P_SEGMENT].x + SEG_PW / 2 ? K1_STALA : K1_JEDNORAZOWA;
        if (sa.dysk)
            do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_TRWALOSC, (uint32_t)nr, s, 0, 0, 0, 0));
        break;
    }
    case P_GRAFIKA:
        if (sa.karta)
            do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_GRAFIKA, (uint32_t)nr, !bit(sa.grafika, nr), 0, 0, 0, 0));
        break;
    case P_MIKROFON: { /* 0.14.0 step 4: from the application's next start */
        int g = !bit(sa.mikrofon, nr);
        k1_log(TAG, "aplikacje: %s — mikrofon %s", k1_strefa(nr)->tytul, g ? "włączony" : "wyłączony");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_STREFA_GRAFIKA, (uint32_t)nr, g, K1_PRZEL_MIKROFON, 0, 0, 0));
        sa.mikrofon = g ? sa.mikrofon | 1 << (nr - 1) : sa.mikrofon & ~(1 << (nr - 1));
        break;
    }
    case P_USUN:
        if (!bit(sa.dzialaja, nr))
            pytana = nr, z_danymi = 0;
        break;
    case P_DANE:
        z_danymi = !z_danymi;
        break;
    case P_TAK:
        k1_log(TAG, "aplikacje: usuń %s%s", k1_strefa(nr)->tytul, z_danymi ? " (z danymi)" : "");
        do_nadzorcy(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, nr, 0, K1_STREFA_USUN, z_danymi, 0));
        pytana = 0;
        break;
    default: /* P_NIE */
        pytana = 0;
    }
}

int sklep_ust_klik(int32_t x, int32_t y)
{
    int nr[K1_STREFY_MAKS], b;
    if (!sklep_ust_zakladki())
        return 0;
    b = k1_segment_trafienie(TRESC_X, ZAKLADKI_Y, ZAKLADKI_W + 60, ZAKLADKI_H, 2, x, y);
    if (b >= 0) {
        zakladka = b;
        pytana = 0;
        k1_log(TAG, "aplikacje: zakładka %s", b == 0 ? "Ze Sklepu" : "Otwieranie plików");
        if (b == 1)
            aplikacje_loguj();
        k1_apl_odswiez(&apl);
        return 1;
    }
    if (zakladka != 0 || (b = pod(x, y)) < 0)
        return 0;
    zainstalowane(nr);
    klik_karty(nr[b / P_LICZBA], b % P_LICZBA, x);
    k1_apl_odswiez(&apl); /* the question, the box: drawn now (a setting comes back from nadzorca anyway) */
    return 1;
}

void sklep_ust_zamknij(void)
{
    pytana = 0;
}
