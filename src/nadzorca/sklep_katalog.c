/* K1 nadzorca — the Sklep's catalog (0.14.0 step 2a, ADR 0066 pkt 5, T5, T6): what K1 knows of each application from
 * the Sklep — the catalog's entry for it (k1_sklep.h), the waiting of its image, its installed line (sklep.c reads it from
 * skarbiec once after the start) — and the state the Sklep window and gui see (sklep_stan).
 *   - a check: the download zone downloads releases/latest/download/k1-sklep.bin into one end of a socket pair, the
 *     writing program in mode SKLEP (instalacja.c, inst_sklep) reads the other end, checks the signature and the
 *     freshness by the HTTPS server's time and gives us a memfd: that time and the catalog's bytes. nadzorca reads them
 *     with the same parser (fail closed) — never what the signature check did not pass;
 *   - when: once after K1 has a network (PO_SIECI s), then every CO_ILE s; when the Sklep window opens and the last check
 *     is older than SWIEZY s; after the waiting of an image (ADR 0056 D1: A — K1_OGL_ZWLOKA after K1 first saw it, a
 *     later catalog that still names it confirms it for "Zainstaluj"; the times are the server's);
 *   - an entry for a zone that is not a row with zrodlo SKLEP in this K1 is skipped; an image built for an incompatible base
 *     image (T6, since ADR 0073 the base's compatibility — Debian's release and the base's package names, not the image's
 *     root hash, which changes with every release: the catalog's against /rdzen/strefy/baza.zgodnosc) waits for an update
 *     of K1 (INNA_BAZA).
 * The test image checks by itself only with the disk "k1-test-sklep" (scripts/test-sklep.sh: the test server; the zone in
 * test mode, a developer build takes the catalog unsigned; a check every CO_ILE_TEST s). What K1 saw is kept in memory:
 * after a restart an image that is not installed yet (or a new image of an installed application — step 2b, the update
 * in the background: sklep_obrazy.c) waits again. Part of nadzorca. */
#include "nadzorca.h"

#include <sys/socket.h>

#include "k1_bajty.h"
#include "k1_ogloszenie.h"
#include "k1_sklep.h"

#define KAT_CEL "latest/download/" K1_SKLEP_PLIK
#define PO_SIECI 60.0
#define CO_ILE (6.0 * 3600)
#define CO_ILE_TEST 60.0           /* step 2b: the test of the Sklep — a new catalog (an update) within a minute */
#define SWIEZY (10.0 * 60)         /* the window opened: a check when the last one is older */
#define WAZNY (24.0 * 3600)        /* "Zainstaluj" with a catalog accepted at most this long ago */
#define POTWIERDZ_PO (K1_OGL_ZWLOKA + 60.0)
#define POTWIERDZ_TEST 20.0        /* the test server's time jumps ahead instead (test-sklep.sh) */
#define LIMIT_S (10.0 * 60)
#define PONOW (10.0 * 60)          /* a check that failed: the next one */
#define ZNAK_TESTU "k1-test-sklep"
#define BAZA "/rdzen/strefy/baza.zgodnosc" /* ADR 0073: scripts/zgodnosc-bazy.py */

struct sklep_apl sklep_apl[K1_STREFY_MAKS + 1];
int sklep_katalog_stan = K1_SKLEP_KAT_NIE_MA;
int sklep_test = -1;

static struct k1_sklep kat;
static int kat_jest;               /* an accepted catalog */
static double kat_od = -1;         /* when (k1_teraz) */
static uint64_t kat_czas;          /* the server's time it came with */
static struct k1_sklep_zwloka zw[K1_STREFY_MAKS + 1];
static int praca, wynik_mem = -1, gniazdo = -1;
static double praca_od, nastepne = -1, siec_od = -1, potwierdz = -1;
static char baza[65];              /* this K1's base image's compatibility hash ("": none read) */

static void zamknij(int *fd)
{
    if (*fd >= 0)
        close(*fd);
    *fd = -1;
}

static int zajete(void)
{
    struct usluga *z = usluga_profilu(k1_strefa(K1_STREFA_POBIERANIE)->profil);
    return praca || sklep_zajety() || instalator()->pid > 0 || (z != NULL && z->pid > 0);
}

static void moja_baza(void)
{
    char t[160];
    ssize_t r = baza[0] ? 0 : k1_czytaj_plik(AT_FDCWD, BAZA, t, sizeof t);
    if (r >= 64) {
        memcpy(baza, t, 64);
        baza[64] = '\0';
    }
}

static const struct k1_sklep_wpis *wpis(int nr)
{
    const struct k1_strefa_opis *z = k1_strefa(nr);
    return kat_jest && z != NULL && z->zrodlo == K1_OBRAZ_SKLEP ? k1_sklep_wpis(&kat, (uint32_t)nr) : NULL;
}

static int inna_baza(void)
{
    moja_baza();
    return baza[0] == '\0' || !k1_sklep_ta_sama_baza(baza, kat.baza);
}

int sklep_stan(int nr, int32_t *mib, int32_t *d)
{
    const struct k1_sklep_wpis *w = wpis(nr);
    struct k1_obraz_strefy o;
    int praca_nr = sklep_praca(nr);
    *mib = 0, *d = 0;
    if (sklep_apl[nr].linia[0] && k1_obraz_strefy_czytaj(sklep_apl[nr].linia, strlen(sklep_apl[nr].linia), &o) == 0)
        *mib = (int32_t)((o.bajty + (1u << 20) - 1) >> 20);
    else if (w != NULL)
        *mib = (int32_t)((w->o.bajty + (1u << 20) - 1) >> 20);
    if (praca_nr == K1_STREFA_INSTALUJ) {
        *d = sklep_apl[nr].procent;
        return K1_SKLEP_POBIERA;
    }
    if (praca_nr == K1_STREFA_USUN)
        return K1_SKLEP_USUWA;
    if (sklep_apl[nr].linia[0])
        return K1_SKLEP_ZAINSTALOWANA;
    if (w == NULL)
        return K1_SKLEP_BRAK;
    if (inna_baza())
        return K1_SKLEP_INNA_BAZA;
    if (!zw[nr].potwierdzone) {
        uint64_t s = k1_sklep_zwloka_zostalo(&zw[nr], kat_czas + (uint64_t)(k1_teraz() - kat_od));
        *d = (int32_t)((s + 59) / 60 > 20 ? 20 : (s + 59) / 60);
        return K1_SKLEP_CZEKA;
    }
    return K1_SKLEP_DO_INSTALACJI;
}

size_t sklep_katalog_linia(int nr, char *t, size_t n, struct k1_obraz_strefy *o, uint32_t *wersja)
{
    const struct k1_sklep_wpis *w = wpis(nr);
    if (w == NULL || !zw[nr].potwierdzone || inna_baza() || k1_teraz() - kat_od > WAZNY || w->dl + 1 > n ||
        strcmp(zw[nr].linia, w->linia) != 0)
        return 0;
    memcpy(t, w->linia, w->dl + 1);
    *o = w->o;
    *wersja = kat.wersja;
    return w->dl;
}

static void zacznij(void)
{
    int para[2];
    if (socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, para) != 0)
        return;
    zamknij(&wynik_mem);
    wynik_mem = k1_memfd_nowy("k1-sklep");
    if (wynik_mem < 0 || inst_sklep(para[1], wynik_mem, sklep_test == 1) != 0) {
        k1_log(TAG, "sklep: katalogu nie sprawdzę (program zapisujący się nie uruchomił)");
        close(para[0]), close(para[1]);
        return;
    }
    close(para[1]);
    gniazdo = para[0];
    praca = 1, praca_od = k1_teraz();
    sklep_katalog_stan = K1_SKLEP_KAT_SPRAWDZA;
    k1_log(TAG, "sklep: sprawdzam katalog Sklepu%s", sklep_test == 1 ? " (test Sklepu)" : "");
    if (!strefa_pobierania(KAT_CEL, sklep_test == 1))
        zamknij(&gniazdo); /* the writing program sees the end at once */
    sklep_okno_katalog();
}

int sklep_katalog_gniazdo(void)
{
    int fd = gniazdo;
    gniazdo = -1;
    return fd;
}

void sklep_katalog_strefa_koniec(void)
{
    zamknij(&gniazdo);
}

/* The accepted catalog: the memfd the writing program filled. */
static int przyjmij(void)
{
    static uint8_t b[8 + K1_SKLEP_BAJTY_MAKS + 1];
    ssize_t n = pread(wynik_mem, b, sizeof b, 0);
    struct k1_sklep s;
    if (n < 8 + (ssize_t)K1_SKLEP_NAGLOWEK + 64 || n > 8 + (ssize_t)K1_SKLEP_BAJTY_MAKS ||
        k1_sklep_czytaj(b + 8, (size_t)n - 8, &s) != 0)
        return -1;
    kat = s;
    kat_jest = 1;
    kat_czas = k1_c64(b);
    kat_od = k1_teraz();
    return 0;
}

/* The waiting of each application's image against the new catalog. */
static void zwloki(void)
{
    int nr, czeka = 0;
    for (nr = 1; nr <= K1_STREFY_MAKS; nr++) {
        const struct k1_sklep_wpis *w = wpis(nr);
        if (k1_strefa(nr)->zrodlo != K1_OBRAZ_SKLEP)
            continue;
        int ten_sam = w != NULL && strcmp(w->linia, sklep_apl[nr].linia) == 0; /* step 2b: installed — an update? */
        k1_sklep_zwloka(&zw[nr], w != NULL ? w->linia : NULL, kat_czas);
        if (w != NULL && !zw[nr].potwierdzone && !ten_sam)
            czeka = 1;
        k1_log(TAG, "sklep: %s — %s", k1_strefa(nr)->tytul,
               w == NULL ? "nie ma jej w katalogu" : inna_baza() ? "obraz dla innego obrazu bazowego (czeka na K1)"
               : ten_sam ? "zainstalowany obraz jest aktualny"
               : zw[nr].potwierdzone ? (sklep_apl[nr].linia[0] ? "nowa wersja obrazu gotowa (aktualizacja w tle)"
                                                              : "obraz gotowy do instalacji")
                                     : "nowy obraz czeka (zwłoka wydania)");
    }
    potwierdz = czeka ? k1_teraz() + (sklep_test == 1 ? POTWIERDZ_TEST : POTWIERDZ_PO) : -1;
}

void sklep_katalog_wynik(int32_t r)
{
    praca = 0;
    if (r == 0 && przyjmij() == 0) {
        sklep_katalog_stan = K1_SKLEP_KAT_DOBRY;
        k1_log(TAG, "sklep: katalog przyjęty (%u aplikacji)", kat.n);
        zwloki();
    } else {
        sklep_katalog_stan = r == K1_INST_BLAD_STARSZA ? K1_SKLEP_KAT_STARY : K1_SKLEP_KAT_BLAD;
        k1_log(TAG, "sklep: katalog nie przyjęty (%d)", (int)r);
        nastepne = k1_teraz() + (sklep_test == 1 ? POTWIERDZ_TEST : PONOW); /* not 6 hours: again soon */
    }
    zamknij(&wynik_mem);
    zamknij(&gniazdo);
    sklep_okno_wszystko();
}

void sklep_katalog_teraz(void)
{
    uint32_t a, rr, d;
    int p;
    if (siec_dla_stref(&a, &p, &rr, &d) && (access(TEST, X_OK) != 0 || sklep_test == 1) &&
        (kat_od < 0 || k1_teraz() - kat_od > SWIEZY))
        nastepne = k1_teraz(); /* sklep_katalog_okresowe starts it when nothing else runs */
}

void sklep_katalog_okresowe(double t)
{
    uint32_t a, r, d;
    int p, siec;
    if (etap_startu() != E_PULPIT)
        return;
    if (sklep_test < 0) {
        sklep_test = access(TEST, X_OK) == 0 && dysk_ze_znakiem(ZNAK_TESTU);
        if (sklep_test)
            k1_log(TAG, "sklep: test Sklepu (dysk %s)", ZNAK_TESTU);
    }
    siec = siec_dla_stref(&a, &p, &r, &d);
    if (siec && siec_od < 0)
        siec_od = t, nastepne = nastepne >= 0 && nastepne < t + PO_SIECI ? nastepne : t + PO_SIECI;
    else if (!siec)
        siec_od = -1;
    if (praca && t - praca_od > LIMIT_S) { /* their ends come through uslugi.c; the result: inst_koniec */
        struct usluga *z = usluga_profilu(k1_strefa(K1_STREFA_POBIERANIE)->profil);
        k1_log(TAG, "sklep: sprawdzanie katalogu trwa ponad %.0f min — przerywam", LIMIT_S / 60);
        if (z != NULL && z->pid > 0)
            kill(z->pid, SIGKILL);
        if (instalator()->pid > 0)
            kill(instalator()->pid, SIGKILL);
        praca_od = t;
    }
    if (!siec || zajete() || (access(TEST, X_OK) == 0 && sklep_test != 1))
        return;
    if (nastepne >= 0 && t >= nastepne) {
        nastepne = t + (sklep_test == 1 ? CO_ILE_TEST : CO_ILE);
        zacznij();
    } else if (potwierdz >= 0 && t >= potwierdz) {
        potwierdz = -1;
        k1_log(TAG, "sklep: koniec zwłoki — sprawdzam, czy katalog wciąż ma ten obraz");
        zacznij();
    }
}
