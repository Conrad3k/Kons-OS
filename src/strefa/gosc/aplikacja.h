/* K1 gosc — the program that starts an application from the Sklep (0.14.0 step 3, ADR 0070): its table and the parts of
 * aplikacja.c and aplikacja_paczka.c. */
#ifndef K1_GOSC_APLIKACJA_H
#define K1_GOSC_APLIKACJA_H

#include <stddef.h>

/* The applications whose package comes from their maker's site (ADR 0064 pkt 5: we do not spread their files), one row
 * each: X(image of its row in K1_STREFY — k1.aplikacja=<obraz> from the VMM, the address K1 asks for the newest
 * package (it answers with redirections to the package itself), the hosts the answers may lead to (the host or a
 * subdomain of it), the package's file name at the end of the last address, its top folder, the program in it, the
 * settings file written once under the home (its content: what K1 needs of the application — "" none), the time the
 * application has to quit after its windows were closed, ms, the height of the application's own top bar that K1 hides —
 * px, 0: none; 0.15.0, the owner's decision B: K1's frame has minimise, maximise and close, the application's copies are
 * never shown — kompozytor/xdg.c).
 * Discord (2026-12, Linux 1.0.x): discord.com/api/download?platform=linux&format=tar.gz → discord.com/api/downloads/
 * distributions/app/installers/latest?… → https://stable.dl2.discordapp.net/distro/app/stable/linux/x64/<wersja>/
 * Discord.tar.gz — a small package (the launcher `discord` and Discord's own updater, which installs the application
 * itself into ~/.config/discord from updates.discord.com and keeps it up to date). MINIMIZE_TO_TRAY: without it closing
 * the window would leave Discord running with no window (the zone has no tray). Its window has no frame: the top bar
 * (the title, inbox, help and the three buttons) is part of its page — since the 2025 redesign about 32 px at the default
 * UI density (not published by Discord: the owner checks it on the laptop; a wrong number shows a strip of the bar or
 * hides a strip of the page — then only this number changes). */
#define K1_APL_STREFY(X)                                                                                                \
    X("discord", "https://discord.com/api/download?platform=linux&format=tar.gz", "discord.com discordapp.net",         \
      "Discord.tar.gz", "Discord", "discord", ".config/discord/settings.json",                                           \
      "{\n  \"MINIMIZE_TO_TRAY\": false,\n  \"OPEN_ON_STARTUP\": false\n}\n", 5000, 32)

struct apl_strefy {
    const char *obraz, *adres, *hosty, *plik, *katalog, *program, *ustawienia, *ustawienia_tresc;
    int zamknij_ms, pasek;
};

#define APL_WERSJA_MAKS 24 /* digits and dots */
#define APL_ADRES_MAKS 512

/* aplikacja_paczka.c */
struct apl_pobieranie {
    const struct apl_strefy *a;
    int test;    /* the test server of test-sklep (its certificate not checked) */
    int ster;    /* the VMM: "etap pobieranie N" while downloading; "zamknij" stops it */
    char wersja[APL_WERSJA_MAKS + 1]; /* out: the version on the disk after apl_odswiez ("": none) */
};
enum { APL_JEST = 0, APL_BRAK = -1, APL_ZAMKNIJ = -2 };
/* The newest package, when the maker has one newer than the disk: APL_JEST (a version on the disk — maybe the old one,
 * without the network), APL_BRAK (none), APL_ZAMKNIJ (the VMM closed the machine meanwhile). */
int apl_odswiez(struct apl_pobieranie *p);
const char *apl_katalog(const struct apl_strefy *a); /* where its package is unpacked: <home>/.k1/<obraz>/obecna */
/* 1: `adres` (an answer of the maker) is https on one of the row's hosts (or the test server's in a test) */
int apl_adres_dobry(const struct apl_strefy *a, const char *adres, int test);
/* 1: `adres` is the package itself: its version (digits and dots) into w */
int apl_wersja_z_adresu(const struct apl_strefy *a, const char *adres, char *w);

#endif
