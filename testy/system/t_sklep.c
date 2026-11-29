/* K1 — in-system test: the scenario of scripts/test-sklep.sh (0.14.0 step 1b, ADR 0066 pkt 4). The script adds a small
 * disk with the serial number "k1-test-sklep", an empty K1-DANE, the base image, a network card in QEMU's user network
 * and the test server on its "router", which gives the test application's image — good on the 1st and 5th request,
 * cut short on the 2nd, with a changed data block on the 3rd, with a changed hash block on the 4th. This program asks
 * nadzorca (URUCHOM_STREFE c) to install and delete it and starts it (TRYB_SKLEP); each step's result goes to the log,
 * the script reads it and what nadzorca, the VMM and the guest said. 0.14.0 step 2a: the server gives the Sklep's catalog
 * too — nadzorca installs only an image the catalog names and confirms after its waiting: until then the request is not
 * started (-2) and we ask again. At the end the Sklep window opens and the screen's description goes to the log (as
 * t_opis): the script clicks the window by names. */
#include "k1_test.h"

#define APL K1_STREFA_APLIKACJA_PROBNA
#define INSTALACJA_S 1500 /* the download zone in the emulation: its boot is most of it */

#define KATALOG_S 1800 /* the catalog: two downloads (a waiting of 20 s in the test between) */

static int instaluj(const char *opis)
{
    int r = -2;
    for (int i = 0; i < KATALOG_S / 3 && r == -2; i++) { /* -2: not started — the catalog not confirmed yet */
        r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, APL, 0, K1_STREFA_INSTALUJ, 0, 0), NULL, INSTALACJA_S);
        if (r == -2)
            msleep(3000);
    }
    czekaj_strefa(0, 120); /* the download zone ends after the file */
    k1_log(TAG, "sklep: instalacja (%s): %s", opis, r == 0 ? "zainstalowana" : "nieudana");
    return r;
}

static int usun(void)
{
    int r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, APL, 0, K1_STREFA_USUN, 0, 0), NULL, 300);
    k1_log(TAG, "sklep: usunięcie: %s", r == 0 ? "usunięta" : "nieudane");
    return r;
}

/* The application in the guest's mode `tryb` (TRYB_SKLEP; 0: as a user starts it — gui hears why it did not start),
 * until its VMM ends. */
static void uruchom_w(const char *opis, int tryb)
{
    int i, r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, APL, tryb, 0, 0, 0), NULL, 10);
    for (i = 0; i < 100 && r == 0 && find_process("strefa") <= 0; i++)
        msleep(50); /* a VMM that refuses ends in a moment — it may be gone before we look */
    czekaj_strefa(0, 900);
    k1_log(TAG, "sklep: aplikacja (%s) skończyła się", opis);
}

static void uruchom(const char *opis)
{
    uruchom_w(opis, K1_STREFA_TRYB_SKLEP);
}

/* A deleted image (nadzorca does it after the VMM's end): up to 60 s for its job. */
static void po_usunieciu(void)
{
    for (int i = 0; i < 600 && find_process("strefa") > 0; i++)
        msleep(100);
    msleep(3000);
}

int t_sklep_scenariusz(void)
{
    int i;
    for (i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    for (i = 0; i < 1200 && !jest_adres(); i++)
        msleep(100);
    k1_log(TAG, "sklep: tryb testu Sklepu, sieć %s", jest_adres() ? "jest" : "BRAK");
    uruchom_w("przed instalacją", 0); /* not installed: its VMM refuses, gui shows why */
    instaluj("dobry obraz");
    uruchom("zainstalowana");
    usun();
    uruchom("po usunięciu");
    instaluj("plik obcięty");
    uruchom("po nieudanej instalacji");
    instaluj("zmieniony blok danych");
    uruchom("zmieniony blok danych");
    po_usunieciu();
    uruchom("po usunięciu złego obrazu");
    instaluj("zmienione drzewo");
    uruchom("zmienione drzewo");
    po_usunieciu();
    instaluj("dobry obraz znowu");
    uruchom("zainstalowana znowu");
    k1_log(TAG, "sklep: koniec scenariusza");
    zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM, 0, K1_APL_SKLEP, 0, 0, 0, 0), NULL, 10); /* step 2a: the window */
    return t_opis_scenariusz(); /* the screen's description: the script clicks by names */
}
