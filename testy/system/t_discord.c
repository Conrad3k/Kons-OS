/* K1 — in-system test: the scenario of scripts/test-discord.sh (0.14.0 step 3, ADR 0070). The script adds the disks
 * "k1-test-sklep" (nadzorca's test of the Sklep: the test server, short waits) and "k1-test-discord" (this scenario), an
 * empty K1-DANE and the test server, which plays the Sklep (a catalog with Discord's layer) and discord.com (the address
 * of the newest package redirects to …/<version>/Discord.tar.gz). This program installs Discord from the Sklep and starts
 * it again and again in the guest's mode TRYB_APLIKACJA (gosc/aplikacja.c asks the test server); the script decides
 * what the server answers each time and reads what the guest's starting program and the "Discord" in its package said.
 * 0.14.0 step 4: then the screen's description (the disk "k1-test-opis") — the script checks Discord's card in
 * Ustawienia → Aplikacje (the switch "Mikrofon", on after installing). */
#include "k1_test.h"

#define APL K1_STREFA_DISCORD
#define INSTALACJA_S 1500
#define KATALOG_S 1800

static void instaluj(void)
{
    int r = -2;
    for (int i = 0; i < KATALOG_S / 3 && r == -2; i++) { /* -2: the catalog not confirmed yet (its waiting) */
        r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, APL, 0, K1_STREFA_INSTALUJ, 0, 0), NULL, INSTALACJA_S);
        if (r == -2)
            msleep(3000);
    }
    czekaj_strefa(0, 120);
    k1_log(TAG, "discord: instalacja: %s", r == 0 ? "zainstalowana" : "nieudana");
}

/* Discord in the test mode, until its VMM ends; `n` — which start (the script's answers follow it) */
static void uruchom(int n)
{
    int i, r;
    k1_log(TAG, "discord: start %d", n);
    r = zapytaj(k1_komunikat_nowy(K1_KOM_URUCHOM_STREFE, 0, APL, K1_STREFA_TRYB_APLIKACJA, 0, 0, 0), NULL, 10);
    for (i = 0; i < 100 && r == 0 && find_process("strefa") <= 0; i++)
        msleep(50);
    czekaj_strefa(0, 1200);
    k1_log(TAG, "discord: start %d skończony", n);
}

int t_discord_scenariusz(void)
{
    int i;
    for (i = 0; i < 600 && find_process("gui") <= 0; i++)
        msleep(100);
    for (i = 0; i < 1200 && !jest_adres(); i++)
        msleep(100);
    k1_log(TAG, "discord: tryb testu Discorda, sieć %s", jest_adres() ? "jest" : "BRAK");
    instaluj();
    for (i = 1; i <= 6; i++)
        uruchom(i);
    k1_log(TAG, "discord: koniec scenariusza");
    return t_opis_scenariusz(); /* 0.14.0 step 4: the screen's description — the script clicks Ustawienia by names */
}
