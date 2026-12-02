/* K1 nadzorca — which image an application from the Sklep runs (0.14.0 step 2b, ADR 0066 pkt 6). Two places in skarbiec
 * (k1_ob_obrazu): the image it runs and, after an update, a new one; the jobs on them are sklep.c's, here when and why:
 *   - the user's requests (the Sklep window, Ustawienia → Aplikacje) and the test program's: INSTALUJ into place 0 (both
 *     lines and the mark deleted first, the old pieces too), USUN (both places; with the data its disk in skarbiec too —
 *     the owner's D3: A); the window's and Ustawienia's wait while another job runs;
 *   - an update in the background: an accepted catalog names, for this base image and after the waiting, another image
 *     than the installed one, and "Sprawdzaj sam" is on (the same switch as K1's updates, ADR 0046) — the mark first,
 *     then the download into the other place (AKTUALIZUJ); the application runs the old image meanwhile;
 *   - its next start is the new image's first one (sklep_linia gives its VMM the new line — the VMM finds the place by it):
 *     the guest's first picture in the window (STREFA_OBRAZ_W_OKNIE) keeps it (ZATWIERDZ: the old line, the mark, the
 *     old pieces); a wrong image (the VMM's code 9, or none found: 3) or a machine that failed (6, 7) before that picture
 *     sends it away (WYCOFAJ) and the application opens again with the old one — a failed one is not downloaded again
 *     until the catalog names another (in memory: after a restart it is tried once more). Closed by the user before its
 *     picture, or out of memory: the next start tries again;
 *   - a wrong image of the one it runs (code 9): deleted (USUN), the pulpit says so.
 * Part of nadzorca. */
#include "sklep_wew.h"

#define PONOW (10.0 * 60) /* an update that failed: the next try */
#define PONOW_TEST 30.0

static int do_usuniecia[K1_STREFY_MAKS + 1], do_wycofania[K1_STREFY_MAKS + 1], do_zatwierdzenia[K1_STREFY_MAKS + 1];
static int otworz_po[K1_STREFY_MAKS + 1];        /* after WYCOFAJ: open it again (with the old image) */
static double ponow[K1_STREFY_MAKS + 1];          /* no update before this */
static struct { int praca, z_danymi; } prosby[K1_STREFY_MAKS + 1]; /* the window's, waiting for a free moment */

int sklep_linia(int nr)
{
    struct sklep_apl *a;
    const char *t;
    if (nr < 1 || nr > K1_STREFY_MAKS || !sklep_spis_gotowy() ||
        (sk.nr == nr && (sk.praca == P_INSTALUJ || sk.praca == P_USUN || sk.praca == P_SPIS)))
        return -1; /* not while it is written or deleted */
    a = &sklep_apl[nr];
    a->proba = a->nowe >= 0 && a->nowa[0] != '\0' && !do_wycofania[nr];
    t = a->proba ? a->nowa : a->linia;
    if (a->proba)
        k1_log(TAG, "sklep: %s — pierwszy start nowego obrazu (miejsce %d)", k1_strefa(nr)->tytul, a->nowe);
    return t[0] ? k1_memfd_z_danymi("k1-linia-obrazu", t, strlen(t)) : -1;
}

/* The steps of USUN (both places, the mark; the pieces counted by their lines) — how many. */
static int kroki_usun(int nr, struct krok *k)
{
    const struct sklep_apl *a = &sklep_apl[nr];
    uint32_t ile[2] = { 0, 0 };
    int n = 0;
    if (a->miejsce >= 0)
        ile[a->miejsce] = sklep_kawalki(a->linia);
    if (a->nowe >= 0)
        ile[a->nowe] = sklep_kawalki(a->nowa);
    k[n++] = (struct krok){ K_USUN, 0, k1_ob_obrazu(0, K1_OBRAZ_KAWALKI), 0, 0 };
    k[n++] = (struct krok){ K_USUN, 1, k1_ob_obrazu(1, K1_OBRAZ_KAWALKI), 0, 0 };
    k[n++] = (struct krok){ K_USUN, 0, K1_OB_OBRAZ_NOWY, 0, 0 };
    k[n++] = (struct krok){ K_KAWALKI, 0, 0, ile[0], 0 };
    k[n++] = (struct krok){ K_KAWALKI, 1, 0, ile[1], 0 };
    return n;
}

int sklep_prosba(int nr, int praca, int z_testu, int z_danymi)
{
    struct krok k[KROKI_MAKS];
    int n, p = praca == K1_STREFA_INSTALUJ ? P_INSTALUJ : P_USUN;
    if (k1_strefa_ze_sklepu(nr) && sklep_spis_gotowy()) {
        n = kroki_usun(nr, k); /* INSTALUJ: the same, then the download into place 0 */
        if (p == P_INSTALUJ)
            k[n++] = (struct krok){ K_POBIERZ, 0, 0, 0, 0 };
        if (sklep_zacznij(nr, p, k, n, z_testu, z_danymi) == 0) {
            prosby[nr].praca = 0;
            sklep_okno_wszystko();
            return 0;
        }
        if (!z_testu && !sklep_wolny()) { /* another job (an update in the background): after it */
            prosby[nr].praca = praca, prosby[nr].z_danymi = z_danymi;
            k1_log(TAG, "sklep: prośba dla strefy %d czeka na koniec innej pracy", nr);
            return 0;
        }
    }
    k1_log(TAG, "sklep: prośba dla strefy %d odrzucona (zajęte albo nie ze Sklepu)", nr);
    return -1;
}

void sklep_obraz_w_oknie(int nr)
{
    struct sklep_apl *a = nr >= 1 && nr <= K1_STREFY_MAKS ? &sklep_apl[nr] : NULL;
    if (a == NULL || !a->proba)
        return;
    a->proba = 0;
    do_zatwierdzenia[nr] = 1;
    k1_log(TAG, "sklep: %s — nowy obraz uruchomił się (pierwszy obraz w oknie) — zostaje", k1_strefa(nr)->tytul);
}

int sklep_strefa_zakonczona(int nr, int powod)
{
    struct sklep_apl *a;
    if (!k1_strefa_ze_sklepu(nr))
        return 0;
    a = &sklep_apl[nr];
    if (a->proba) { /* the new image's first start ended before its first picture */
        a->proba = 0;
        if (powod == K1_STREFA_KONIEC_AWARIA || powod == K1_STREFA_KONIEC_BLAD)
            snprintf(a->odrzucona, sizeof a->odrzucona, "%s", a->nowa); /* not again until another one */
        else if (powod != K1_STREFA_KONIEC_OBRAZ && powod != K1_STREFA_BRAK_OBRAZU)
            return 0; /* closed by the user, or the memory: the next start tries again */
        k1_log(TAG, "sklep: %s — pierwszy start nowego obrazu nieudany (powód %d) — wracam do poprzedniego",
               k1_strefa(nr)->tytul, powod);
        do_wycofania[nr] = 1;
        otworz_po[nr] = 1;
        return 1; /* no window: K1 opens it again with the old image */
    }
    if (powod == K1_STREFA_KONIEC_OBRAZ) { /* step 1b: a wrong image goes */
        do_usuniecia[nr] = 1;
        a->blad = K1_SKLEP_BL_OBRAZ;
    }
    return 0;
}

/* ZATWIERDZ: the new image is the one — the old line, the mark, the old pieces. */
static int zatwierdz(int nr)
{
    struct sklep_apl *a = &sklep_apl[nr];
    struct krok k[3];
    int stare = a->miejsce;
    if (a->nowe < 0)
        return 1;
    k[0] = (struct krok){ K_USUN, 0, stare >= 0 ? k1_ob_obrazu((unsigned)stare, K1_OBRAZ_KAWALKI) : K1_OB_OBRAZ_NOWY, 0, 0 };
    k[1] = (struct krok){ K_USUN, 0, K1_OB_OBRAZ_NOWY, 0, 0 };
    k[2] = (struct krok){ K_KAWALKI, stare >= 0 ? (unsigned)stare : 0, 0, stare >= 0 ? sklep_kawalki(a->linia) : 0, 0 };
    if (sklep_zacznij(nr, P_ZATWIERDZ, k, 3, 0, 0) != 0)
        return 0;
    memcpy(a->linia, a->nowa, sizeof a->linia); /* from now on the VMM gets this one */
    a->miejsce = a->nowe;
    a->nowa[0] = '\0';
    a->nowe = -1;
    return 1;
}

/* WYCOFAJ: the new image goes — its line first, the mark, its pieces. */
static int wycofaj(int nr)
{
    struct sklep_apl *a = &sklep_apl[nr];
    struct krok k[3];
    if (a->nowe < 0)
        return 1;
    k[0] = (struct krok){ K_USUN, 0, k1_ob_obrazu((unsigned)a->nowe, K1_OBRAZ_KAWALKI), 0, 0 };
    k[1] = (struct krok){ K_USUN, 0, K1_OB_OBRAZ_NOWY, 0, 0 };
    k[2] = (struct krok){ K_KAWALKI, (unsigned)a->nowe, 0, sklep_kawalki(a->nowa), 0 };
    if (sklep_zacznij(nr, P_WYCOFAJ, k, 3, 0, 0) != 0)
        return 0;
    a->nowa[0] = '\0';
    a->nowe = -1;
    return 1;
}

/* An update in the background, when the catalog has another image for it (or the waiting new one is no longer the
 * catalog's): 1 when a job started. */
static int aktualizuj(int nr, double t)
{
    struct sklep_apl *a = &sklep_apl[nr];
    struct usluga *u = usluga_profilu(k1_strefa(nr)->profil);
    char l[LINIA_MAKS];
    struct k1_obraz_strefy o;
    uint32_t w;
    struct krok k[3];
    unsigned m;
    if (a->linia[0] == '\0' || a->miejsce < 0 || t < ponow[nr] || !akt_sam() ||
        sklep_katalog_linia(nr, l, sizeof l, &o, &w) == 0)
        return 0;
    if (a->nowe >= 0) {
        if (strcmp(l, a->nowa) == 0 || (u != NULL && u->pid > 0))
            return 0;
        k1_log(TAG, "sklep: %s — katalog ma inny obraz niż czekający: czekający usunięty", k1_strefa(nr)->tytul);
        return wycofaj(nr);
    }
    if (strcmp(l, a->linia) == 0 || strcmp(l, a->odrzucona) == 0)
        return 0;
    m = 1u - (unsigned)a->miejsce;
    k[0] = (struct krok){ K_ZNACZNIK, m, 0, 0, 0 };
    k[1] = (struct krok){ K_USUN, m, k1_ob_obrazu(m, K1_OBRAZ_KAWALKI), 0, 0 };
    k[2] = (struct krok){ K_POBIERZ, m, 0, 0, 0 };
    k1_log(TAG, "sklep: %s — nowa wersja obrazu w katalogu: pobieram ją w tle (miejsce %u)", k1_strefa(nr)->tytul, m);
    if (sklep_zacznij(nr, P_AKTUALIZUJ, k, 3, 0, 0) == 0)
        return 1;
    ponow[nr] = t + (sklep_test == 1 ? PONOW_TEST : PONOW);
    return 0;
}

void sklep_obrazy_okresowe(double t)
{
    if (!sklep_spis_gotowy())
        return;
    for (int nr = 1; nr <= K1_STREFY_MAKS && sklep_wolny(); nr++) {
        struct usluga *u = usluga_profilu(k1_strefa(nr)->profil);
        int dziala = u != NULL && u->pid > 0;
        if (k1_strefa(nr)->zrodlo != K1_OBRAZ_SKLEP)
            continue;
        if (do_zatwierdzenia[nr])
            do_zatwierdzenia[nr] = !zatwierdz(nr);
        else if (do_wycofania[nr] && !dziala)
            do_wycofania[nr] = !wycofaj(nr);
        else if (do_usuniecia[nr] && !dziala)
            do_usuniecia[nr] = sklep_prosba(nr, K1_STREFA_USUN, 0, 0) != 0 && !prosby[nr].praca;
        else if (prosby[nr].praca && !dziala)
            sklep_prosba(nr, prosby[nr].praca, 0, prosby[nr].z_danymi);
        else
            aktualizuj(nr, t);
    }
}

void sklep_obrazy_koniec(void)
{
    struct sklep_apl *a = &sklep_apl[sk.nr];
    const char *tytul = k1_strefa(sk.nr)->tytul;
    int nr = sk.nr, dobrze = sk.wynik == 0;
    double s = k1_teraz() - sk.od;
    switch (sk.praca) {
    case P_INSTALUJ:
        k1_log(TAG, "sklep: %s — %s (%.0f s)", tytul,
               dobrze ? "obraz zainstalowany w skarbcu" : "instalacja nieudana, zapisane kawałki usunięte", s);
        a->nowa[0] = '\0', a->nowe = -1, a->odrzucona[0] = '\0';
        a->miejsce = dobrze ? 0 : -1;
        snprintf(a->linia, sizeof a->linia, "%s", dobrze ? sk.linia : "");
        if (dobrze)
            a->blad = 0, sesja_zainstalowana(nr); /* 0.14.0 step 4 (D5): the microphone's switch as after installing */
        break;
    case P_USUN:
        k1_log(TAG, "sklep: %s — %s (%.0f s)", tytul, dobrze ? "obraz usunięty ze skarbca" : "usuwanie nieudane", s);
        a->linia[0] = a->nowa[0] = '\0', a->miejsce = a->nowe = -1; /* the lines went first: not installed */
        if (sk.z_danymi) /* D3: A — its disk in skarbiec too */
            strefa_dane_usun(nr);
        break;
    case P_AKTUALIZUJ:
        if (dobrze) {
            snprintf(a->nowa, sizeof a->nowa, "%s", sk.linia);
            for (int i = 0; i < sk.n; i++)
                if (sk.kroki[i].rodzaj == K_POBIERZ)
                    a->nowe = (int)sk.kroki[i].miejsce;
        } else {
            ponow[nr] = k1_teraz() + (sklep_test == 1 ? PONOW_TEST : PONOW);
        }
        k1_log(TAG, "sklep: %s — %s (%.0f s)", tytul,
               dobrze ? "nowy obraz pobrany w tle — aplikacja dostanie go przy następnym starcie"
                      : "nowego obrazu nie pobrano (spróbuję później)", s);
        break;
    case P_ZATWIERDZ:
        k1_log(TAG, "sklep: %s — nowy obraz został, poprzedni usunięty%s", tytul, dobrze ? "" : " (z błędem)");
        break;
    case P_WYCOFAJ:
        k1_log(TAG, "sklep: %s — nowy obraz usunięty, aplikacja zostaje przy poprzednim%s", tytul, dobrze ? "" : " (z błędem)");
        ponow[nr] = k1_teraz() + (sklep_test == 1 ? PONOW_TEST : PONOW); /* the catalog's image again — not at once */
        if (otworz_po[nr]) {
            otworz_po[nr] = 0;
            strefa_uruchom_znowu(nr);
        }
        break;
    default: /* P_SPRZATAJ: only when there was something */
        if (sk.usuniete > 0 || !dobrze)
            k1_log(TAG, "sklep: %s — pozostałości przerwanej pracy usunięte (%u obiektów)%s", tytul, sk.usuniete,
                   dobrze ? "" : ", z błędem");
    }
}
