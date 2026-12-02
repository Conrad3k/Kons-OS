/* K1 nadzorca — what skarbiec holds of the applications from the Sklep, read once after the start (0.14.0 step 2a; step
 * 2b, ADR 0066 pkt 6: two places). For every row with zrodlo SKLEP a job P_SPIS reads the lines of both places and the
 * mark K1_OB_OBRAZ_NOWY (sklep.c, the image channel); k1_sklep_miejsca says from them which image the application runs,
 * which new one waits for its first start, and what a job stopped half-way (the power went off) left: then a job
 * P_SPRZATAJ deletes it — a place's line, its pieces (only when piece 0 is there: every job leaves pieces 0..k, never
 * a hole — sklep.c), the mark. What it read is the line K1 gives the zone's VMM (fd 12): it came from the signed
 * catalog when it was downloaded, and only nadzorca writes it. Until every application is read nadzorca says nothing
 * of their state (sklep_okno.c) and starts none of them. Part of nadzorca. */
#include "sklep_wew.h"

#include "k1_sklep.h"

static int gotowy, ostatni;                          /* every application read; the last one read */
static double odczekaj;                              /* skarbiec not ready: again after this */
static struct k1_sklep_miejsca sprzatanie[K1_STREFY_MAKS + 1];
static int do_sprzatania[K1_STREFY_MAKS + 1];

int sklep_spis_gotowy(void)
{
    return gotowy;
}

void sklep_spis_koniec(void)
{
    struct sklep_apl *a = &sklep_apl[sk.nr];
    struct k1_sklep_miejsca m;
    int linia[2] = { sk.czytane[0][0] != '\0', sk.czytane[1][0] != '\0' };
    char z = sk.czytane[2][0];
    if (sk.wynik != 0) { /* skarbiec went away: this one again, in a while */
        odczekaj = k1_teraz() + 5.0;
        return;
    }
    k1_sklep_miejsca(linia, z == '0' ? 0 : z == '1' ? 1 : z == 'x' ? 2 : -1, &m);
    a->miejsce = m.biezace, a->nowe = m.nowe;
    snprintf(a->linia, sizeof a->linia, "%s", m.biezace >= 0 ? sk.czytane[m.biezace] : "");
    snprintf(a->nowa, sizeof a->nowa, "%s", m.nowe >= 0 ? sk.czytane[m.nowe] : "");
    k1_log(TAG, "sklep: %s — %s%s", k1_strefa(sk.nr)->tytul, a->linia[0] ? "zainstalowana" : "nie jest zainstalowana",
           a->nowa[0] ? " (nowy obraz czeka na pierwszy start)" : "");
    sprzatanie[sk.nr] = m;
    do_sprzatania[sk.nr] = m.sprzatac[0] || m.sprzatac[1] || m.znacznik;
    ostatni = sk.nr;
}

/* What a stopped job left of zone nr: its steps (sklep_wew.h), how many. */
static int kroki(int nr, struct krok *k)
{
    int n = 0;
    for (unsigned p = 0; p < K1_OBRAZ_MIEJSCA; p++) {
        if (!sprzatanie[nr].sprzatac[p])
            continue;
        k[n++] = (struct krok){ K_USUN, p, k1_ob_obrazu(p, K1_OBRAZ_KAWALKI), 0, 0 };
        k[n++] = (struct krok){ K_CZYTAJ, p, k1_ob_obrazu(p, 0), 0, 0 };
        k[n++] = (struct krok){ K_KAWALKI, p, 0, K1_OBRAZ_KAWALKI, 1 };
    }
    if (sprzatanie[nr].znacznik)
        k[n++] = (struct krok){ K_USUN, 0, K1_OB_OBRAZ_NOWY, 0, 0 };
    return n;
}

void sklep_spis(void)
{
    struct krok k[KROKI_MAKS];
    int nr;
    if (!sklep_wolny() || k1_teraz() < odczekaj)
        return;
    if (gotowy) { /* then what stopped jobs left, one application at a time */
        for (nr = 1; nr <= K1_STREFY_MAKS; nr++)
            if (do_sprzatania[nr] && sklep_zacznij(nr, P_SPRZATAJ, k, kroki(nr, k), 0, 0) == 0) {
                do_sprzatania[nr] = 0;
                return;
            }
        return;
    }
    for (nr = ostatni + 1; nr <= K1_STREFY_MAKS && k1_strefa(nr)->zrodlo != K1_OBRAZ_SKLEP; nr++)
        ;
    if (nr > K1_STREFY_MAKS) {
        gotowy = 1;
        k1_log(TAG, "sklep: spis zainstalowanych aplikacji gotowy");
        sklep_okno_wszystko();
        return;
    }
    k[0] = (struct krok){ K_CZYTAJ, 0, k1_ob_obrazu(0, K1_OBRAZ_KAWALKI), 0, 0 };
    k[1] = (struct krok){ K_CZYTAJ, 1, k1_ob_obrazu(1, K1_OBRAZ_KAWALKI), 0, 0 };
    k[2] = (struct krok){ K_CZYTAJ, 0, K1_OB_OBRAZ_NOWY, 0, 0 };
    memset(sk.czytane, 0, sizeof sk.czytane);
    if (sklep_zacznij(nr, P_SPIS, k, 3, 0, 0) != 0)
        odczekaj = k1_teraz() + 5.0; /* skarbiec not ready yet */
}
