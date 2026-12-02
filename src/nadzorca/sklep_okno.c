/* K1 nadzorca — the Sklep window's channel (0.14.0 step 2a, ADR 0066 pkt 5; KANAL_SKLEPU, the window's fd 4). nadzorca
 * tells the window the catalog's state and each application's (SKLEP_KATALOG, SKLEP_STAN) and takes its two requests: URUCHOM_STREFE c = INSTALUJ / USUN
 * (d = 1: the application's data too — the owner's D3: A). The applications' states go to gui too (its fd 5, the channel
 * of the battery): the Start menu and the bar show what is installed (the owner's D2); since step 2b to Ustawienia too
 * (its fd 4: Aplikacje → "Ze Sklepu", which may ask for USUN as well — wifi.c takes it). Each state is sent when it
 * changes; a new channel (the window opened, gui restarted) gets them all. Part of nadzorca. */
#include "nadzorca.h"

int sklep_kanal = -1;

static struct k1_komunikat do_okna[K1_STREFY_MAKS + 1], do_gui[K1_STREFY_MAKS + 1], do_ust[K1_STREFY_MAKS + 1], katalog;
static int gui_fd = -1, ust_fd = -1;

static int gui(void)
{
    return bateria_kanal >= 0 && gui_kanal_uid == K1_UID_GUI ? bateria_kanal : -1;
}

static void wyslij(int fd, struct k1_komunikat *wyslane, const struct k1_komunikat *k)
{
    if (fd < 0 || memcmp(wyslane, k, sizeof *k) == 0)
        return;
    if (k1_kanal_wyslij(fd, k, sizeof *k, -1) == 0)
        *wyslane = *k;
}

static void stan(int nr)
{
    int32_t mib, d;
    int st;
    struct k1_komunikat k;
    if (k1_strefa(nr)->zrodlo != K1_OBRAZ_SKLEP || !sklep_spis_gotowy()) /* not before we know what is installed */
        return;
    st = sklep_stan(nr, &mib, &d);
    k = k1_komunikat_nowy(K1_KOM_SKLEP_STAN, 0, nr, st, mib, d, sklep_apl[nr].blad);
    wyslij(sklep_kanal, &do_okna[nr], &k);
    wyslij(gui(), &do_gui[nr], &k);
    wyslij(ustaw_kanal, &do_ust[nr], &k); /* 0.14.0 step 2b: Ustawienia → Aplikacje */
}

void sklep_okno_katalog(void)
{
    uint32_t a, r, d;
    int p, siec = siec_dla_stref(&a, &p, &r, &d);
    struct k1_komunikat k = k1_komunikat_nowy(K1_KOM_SKLEP_KATALOG, 0, sklep_katalog_stan, siec != 0, 0, 0, 0);
    wyslij(sklep_kanal, &katalog, &k);
}

void sklep_okno_wszystko(void)
{
    sklep_okno_katalog();
    for (int nr = 1; nr <= K1_STREFY_MAKS; nr++)
        stan(nr);
}

void sklep_nowy_kanal(void)
{
    memset(do_okna, 0, sizeof do_okna);
    memset(&katalog, 0, sizeof katalog);
    sklep_okno_wszystko();
    sklep_katalog_teraz(); /* the window opened: a fresh look at the catalog, unless the last one is recent */
}

void obsluz_sklep_okno(void)
{
    for (int i = 0; i < 16 && sklep_kanal >= 0; i++) {
        struct k1_komunikat k;
        enum k1_odbior_wynik w = k1_odbierz_komunikat(sklep_kanal, K1_UID_SKLEP, K1_KIER_DO_NADZORCY, &k, NULL);
        if (w == K1_ODB_PUSTO)
            return;
        if (w == K1_ODB_KONIEC) {
            close(sklep_kanal);
            sklep_kanal = -1;
            return;
        }
        if (w == K1_ODB_JEST && k.typ == K1_KOM_URUCHOM_STREFE && k.c != 0) /* checked: a zone from the Sklep, b = 0 */
            sklep_prosba(k.a, k.c, 0, k.d);
        else if (w == K1_ODB_JEST && k.typ == K1_KOM_URUCHOM_STREFE && k.b == 0 && k1_strefa_ze_sklepu(k.a) &&
                 sklep_apl[k.a].linia[0]) /* "Otwórz": an installed application from the Sklep, nothing else */
            strefa_uruchom(k.a, 0, 0);
        else
            k1_log(TAG, "sklep: odrzucono komunikat od okna Sklepu");
    }
}

void sklep_okno_okresowe(void)
{
    if (gui() != gui_fd) { /* gui (re)started: every state again */
        gui_fd = gui();
        memset(do_gui, 0, sizeof do_gui);
    }
    if (ustaw_kanal != ust_fd) { /* Ustawienia opened again (step 2b) */
        ust_fd = ustaw_kanal;
        memset(do_ust, 0, sizeof do_ust);
    }
    sklep_okno_wszystko(); /* only what changed goes (the minutes of a waiting, the percent of a download) */
}
