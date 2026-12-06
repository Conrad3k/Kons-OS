/* K1 — identities of the native services and applications (ADR 0007).
 *
 * Every service runs with its own UID/GID (no supplementary groups, no capabilities). The numbers
 * are fixed here because there is no user database in K1: the supervisor assigns them, the screen
 * process checks message senders against them (SO_PASSCRED), the in-system test verifies them. */
#ifndef K1_USLUGI_H
#define K1_USLUGI_H

/* The system services: one line each — everything else follows from it: UIDs and profiles, the services nadzorca
 * starts and restarts, their channels, Zasoby, the image contents, the tests (0.9.0 step 1). The sandbox of each service
 * (its system calls and limits, with the reason for each) is KLATKA_<NAME> in src/nadzorca/profile.c — the build
 * fails without it.
 * X(NAME, profile, UID, program (= /rdzen/system/<program>, log tag K1-<NAME>), name shown in Zasoby,
 *   when it starts: PRZY_STARCIE (and again after it ends) or NA_PROSBE (by its module in nadzorca, never again by itself),
 *   its role at ekran (K1_ROLA_<role>; BRAK: not a client of ekran),
 *   its channels from nadzorca, in this order from fd 3 — after the channel to ekran for a client of ekran
 *   (KANAL_* in src/nadzorca/kanaly.h; skarbiec, ekran and the NA_PROSBE services get theirs from their module)).
 * The profile numbers never change: skarbiec stores data by owner = profile number (k1_komunikat.h, K1_WL_*).
 * The order is the order of starting: skarbiec first (ekran gets its channel to it at start). */
#define K1_SYSTEM(X)                                                                                                    \
    X(SKARBIEC, 8, 103, "skarbiec", "Skarbiec (dane)", PRZY_STARCIE, BRAK, ())                 /* Blob Vault */  \
    X(EKRAN, 2, 101, "ekran", "Ekran (kompozytor okien)", PRZY_STARCIE, BRAK, ())                                     \
    X(WEJSCIE, 1, 100, "wejscie", "Wejście (klawiatura, mysz)", PRZY_STARCIE, WEJSCIE, (KANAL_WEJSC))                  \
    X(GUI, 3, 102, "gui", "Pulpit", PRZY_STARCIE, POWLOKA, (KANAL_PULPITU, KANAL_BATERII, KANAL_SKARBCA))               \
    /* The boot password screen, instead of gui while the vault waits for its password */                        \
    X(LOGOWANIE, 9, 104, "logowanie", "Ekran logowania", PRZY_STARCIE, LOGOWANIE,                                      \
      (KANAL_PULPITU, KANAL_BATERII, KANAL_SKARBCA))                                                                    \
    X(INSTALATOR, 10, 105, "instalator", "Instalator (zapis dysku)", NA_PROSBE, BRAK, ()) /* Writes the disk */    \
    X(CZYTNIK, 15, 106, "czytnik", "Czytnik pendrive'a", NA_PROSBE, BRAK, ()) /* 0.8.0: a USB stick, read only */       \
    X(DEKODER, 16, 107, "dekoder", "Dekoder obrazów", NA_PROSBE, BRAK, ())    /* 0.8.0: one picture, then it ends */ \
    /* 0.9.0 (ADR 0039): the address from the router (DHCP) for the card with a cable; nadzorca sets it */          \
    /* 0.9.1 (ADR 0041): + Wi-Fi — the networks around, logging in with a password; the remembered networks in skarbiec */ \
    X(SIEC, 18, 108, "siec", "Sieć (adres od routera, Wi-Fi)", PRZY_STARCIE, BRAK, (KANAL_SIECI, KANAL_SKARBCA))      \
    /* 0.12.0 step 1 (ADR 0054): sound — the only process with the sound card; its clients get a channel from nadzorca  \
     * (nadzorca/dzwiek.c). Profile 24: the next free one before the zones' film decoders and brokers (they own no data   \
     * in skarbiec, so theirs moved by one: FILMY 25, POSREDNIK 31; 0.14.0 step 1b: the test application's zone took 25 —
     * FILMY 26, POSREDNIK 33; step 2a: the Sklep window took 26 — FILMY 27, POSREDNIK 34; 0.14.0: Discord took 27 —
     * FILMY 28, POSREDNIK 36; 0.17.5: Muzyka took 28, the music decoder 29 — FILMY 30, POSREDNIK 38). */            \
    X(DZWIEK, 24, 111, "dzwiek", "Dźwięk (karta dźwiękowa)", PRZY_STARCIE, BRAK, (KANAL_DZWIEKU))                    \
    /* 0.17.5 (ADR 0084): one music file (MP3, FLAC, WAV, Ogg Vorbis) → its description or its samples, then it ends;  \
     * Muzyka asks nadzorca for it (muzyka.c), as Podgląd for the picture decoder */                                  \
    X(DEKODER_MUZYKI, 29, 112, "dekoder_muzyki", "Dekoder muzyki", NA_PROSBE, BRAK, ())                            \
    /* 0.10.9 step 2 (ADR 0049 pkt 2, 3): the film decoder — this row: nadzorca's question at boot, what the card      \
     * decodes (then it ends); the decoder of each zone follows from the zone's row (K1_PROFIL_FILMY_<ZONE>, below) */ \
    X(FILMY, 30, 109, "filmy", "Dekoder filmów (karta graficzna)", NA_PROSBE, BRAK, ())                            \
    /* 0.10.9 step 5 (ADR 0049 pkt 7): the graphics broker — this row: nadzorca's question at boot, whether the card    \
     * can serve fast graphics (then it ends); the broker of each zone follows from the zone's row, as for FILMY. Its    \
     * profile comes right after those of the zones' film decoders (k1_uslugi.c checks it). */                        \
    X(POSREDNIK, 38, 110, "posrednik", "Pośrednik grafiki (karta graficzna)", NA_PROSBE, BRAK, ())

/* The native applications: one line each — everything else (UIDs, profiles, the Start menu, window names,
 * Zasoby, the sandbox profile, the image contents, the tests) follows from it.
 * X(NAME, application number, profile, UID, program (= directory src/aplikacje/<program>), log tag,
 *   title, description in the Start menu, icon (K1_IK_<icon>), on the bottom bar and the desktop at the first start —
 *   the owner moves them later, 0.7.5; -1: a window of K1 itself, never in the Start menu, ADR 0030 —,
 *   its channels from nadzorca from fd 4 (fd 3 is its channel to ekran; KANAL_* in src/nadzorca/kanaly.h)).
 *   The numbers never change (the profile is the owner of the application's data in skarbiec); a new application
 *   takes the next ones. Applications start on request of gui and are not restarted (the user starts them again). */
#define K1_APLIKACJE(X)                                                                                         \
    X(ZEGAR, 1, 4, 200, "zegar", "K1-ZEGAR", "Zegar", "Godzina i data", ZEGAR, 1, ())                           \
    X(NOTATKI, 2, 5, 201, "notatki", "K1-NOTATKI", "Notatki", "Twoje notatki, zaszyfrowane", NOTATKI, 1,        \
      (KANAL_SKARBCA, KANAL_PLIKU))                                                                             \
    X(USTAWIENIA, 3, 6, 202, "ustawienia", "K1-USTAWIENIA", "Ustawienia", "Wygląd, ekran, mysz, bateria, hasło", \
      USTAWIENIA, 1, (KANAL_USTAWIEN, KANAL_SKARBCA, KANAL_DO_SIECI, KANAL_AKTUALIZACJI))                       \
    X(ZASOBY, 4, 7, 203, "zasoby", "K1-ZASOBY", "Zasoby", "Procesor, pamięć, bateria", ZASOBY, 1, (KANAL_ZASOBOW)) \
    X(INSTALACJA, 5, 11, 204, "instalacja", "K1-INSTALACJA", "Instalator", "Instalacja na dysku, Secure Boot", \
      DYSK, 0, (KANAL_INSTALACJI))                                                                              \
    X(KALKULATOR, 6, 12, 205, "kalkulator", "K1-KALKULATOR", "Kalkulator", "Działania, procenty, pamięć",          \
      KALKULATOR, 1, ())                                                                                        \
    X(PLIKI, 7, 13, 206, "pliki", "K1-PLIKI", "Pliki", "Foldery, pliki i Kosz", FOLDER, 1,                       \
      (KANAL_SKARBCA, KANAL_PLIKU, KANAL_PENDRIVE))                                                             \
    X(WYBOR, 8, 14, 207, "wybor", "K1-WYBOR", "Wybór pliku", "Okno, w którym wybierasz plik dla aplikacji", FOLDER, -1, \
      (KANAL_SKARBCA))                                                                                          \
    X(PODGLAD, 9, 17, 208, "podglad", "K1-PODGLAD", "Podgląd", "Zdjęcia i obrazy", OBRAZ, 0,                    \
      (KANAL_SKARBCA, KANAL_PLIKU, KANAL_DEKODERA))                                                             \
    /* 0.14.0 step 2a (ADR 0066 pkt 5; the owner's D1: A — its own window): the applications from the Sklep, install and \
     * remove; what it knows comes from nadzorca (sklep_okno.c) — never a path, never the catalog's bytes */          \
    X(SKLEP, 10, 26, 209, "sklep", "K1-SKLEP", "Sklep", "Aplikacje do zainstalowania", SKLEP, 0, (KANAL_SKLEPU)) \
    /* 0.17.5 (ADR 0084): music from the folder Muzyka — the library, playing; the files through the music decoder  \
     * (KANAL_MUZYKI: the decoder and the channel to the sound service), never a byte of them read by itself */       \
    X(MUZYKA, 11, 28, 210, "muzyka", "K1-MUZYKA", "Muzyka", "Twoja muzyka: MP3, FLAC, WAV, Ogg", MUZYKA, 0,        \
      (KANAL_SKARBCA, KANAL_PLIKU, KANAL_MUZYKI))

/* 0.14.0 step 1 (ADR 0066, T1): what a zone may use — one line each; a zone's row ORs the bits it has (its column
 * `zgody`). Only the row decides: an image (from the release or, from step 2, from the Sklep) never brings permissions.
 * X(NAME, bit, the words after "Ma dostęp do: " in the Sklep (step 2)) */
#define K1_ZGODY(X)                                                                                                     \
    X(INTERNET, 0, "internetu")       /* connections through Raptor Bridge (D3: the internet and the router) */      \
    X(HOSTY, 1, "serwerów wydań K1")  /* only the hosts of K1_HOSTY_POBIERANIA (the download zone, 0.10.5) */        \
    X(GLOSNIKI, 2, "głośników")       /* a client of the sound service (0.12.0 step 3) */                            \
    X(MIKROFON, 3, "mikrofonu")       /* may hear the microphone — with the session's switch on (0.13.5, ADR 0065) */ \
    X(ROZMOWY, 4, "rozmów głosowych") /* UDP through Raptor Bridge (0.14.0 step 4, ADR 0071: voice calls; D3 as INTERNET) */
#define K1_X_ZGODA(n, bit, ...) K1_ZGODA_##n = 1u << (bit),
enum k1_zgoda { K1_ZGODY(K1_X_ZGODA) };

/* 0.10.0 (ADR 0042): the zones — each a micro machine with its own kernel, run by its own VMM process (program
 * /rdzen/system/strefa, log tag K1-STREFA); one line each, everything else follows from it: the profile and the UID of
 * its VMM (KLATKA_STREFA in src/nadzorca/profile.c with the row's memory), the frame ekran draws, Zasoby, the tests.
 * X(NAME, zone number, profile, UID, image (/rdzen/strefy/<obraz>.img), title, session ("": none), memory of the guest
 *   in MiB, processors (the most it gets — since 0.11.2 never more than the computer has: strefa/kvm.c; 0.11.3: the
 *   browser's sessions K1_STREFA_PROCESORY_MAKS — every processor of the computer), the frame
 *   colour 0xRRGGBB, JEDNORAZOWA (forgets everything when closed) or STALA (its disk in skarbiec — 0.10.0 step 5; the
 *   default: the user changes it in Ustawienia → Przeglądarka, nadzorca keeps the choice),
 *   icon (K1_IK_<icon>) of its mark, 1: the guest's console lines go to K1's log (the test zone only; others: counted),
 *   its line in the Start menu ("": not there; 0.10.0 step 2), 1: it has a window (0: the download zone of 0.10.5 step 2,
 *   ADR 0046 — no window, no display or input devices; it downloads updates and gives K1 the bytes), 1: fast graphics
 *   and films with the card on by default in its session (0.10.9 step 6, the owner's D5: Ogólna yes, Bank and Prywatna
 *   no; the user changes it in Ustawienia → Przeglądarka; only where the card can — ADR 0049), where its files come from
 *   in Pliki (0.11.0 step 2, ADR 0052: "z przeglądarki", with the session's name after " · "),
 *   0.14.0 step 1 (ADR 0066): its BASE IMAGE (obraz bazowy: "baza" — the libraries and our programs every application
 *   shares, ADR 0064 pkt 8; then `image` is only the application's own layer on it, "": none — the download zone;
 *   "" — `image` is the whole image: the test zone), its PERMISSIONS (zgody: K1_ZGODA_* ORed — what it may use; K1 gives
 *   it nothing else, whatever its image says; ADR 0064 pkt 3),
 *   0.14.0 step 1b (ADR 0066 pkt 4): WHERE ITS IMAGE COMES FROM (WYDANIE: with the release of K1 — the A/B slot, the core;
 *   SKLEP: an application from the Sklep — its layer in skarbiec, installed by nadzorca: sklep.c) and its description in
 *   the Sklep ("" for the zones of the release)), the MB of its maker's package it downloads itself at its first opening
 *   (ADR 0070; 0: none — the Sklep window says it beside "Zainstaluj").
 * The numbers never change (a STALA zone's disk in skarbiec belongs to its profile). The test zone's image is only in
 * the test image: the production image has no file for it, nadzorca refuses to start it. 0.10.0 step 2 (ADR 0043, D2):
 * the browser's sessions — each its own zone (machine, colour, UID); since step 5 Ogólna and Bank remember, Prywatna
 * forgets (the test zone remembers: test-strefa checks the disk). 0.14.0 step 1b: the test application — the first row from
 * the Sklep (the test image only: its root hash is in the test core, /rdzen/strefy/<obraz>.sklep), no permissions at
 * all (test-sklep: no network, no sound, no UDP). 0.14.0 step 3 (ADR 0070): Discord — the internet (Raptor Bridge, as the
 * browser: D3, no local network) and the speakers; it remembers (its login), 768 MiB to start with (the owner's
 * decision 2026-12-02 after the measurement — ADR 0064 pkt 7 said 500), its colour; 0.14.0 step 4 (ADR 0071): also the
 * microphone (its switch on from the start — the owner's D5) and voice calls (UDP); its layer has only libraries —
 * Discord itself comes from its maker's site (gosc/aplikacja.c, ADR 0064 pkt 5). Its profile took 27 — FILMY 28, POSREDNIK 36 (they own no data). */
/* 0.11.3: the most processors of one zone — its MP table gives each an 8-bit APIC id (0..253; the I/O APIC 254, 255
 * means "all"); the zone kernel's NR_CPUS (jadro/strefa.config) is at least this */
#define K1_STREFA_PROCESORY_MAKS 254
#define K1_STREFY(X)                                                                                                    \
    X(PROBNA, 1, 19, 300, "probna", "Strefa próbna", "", 128, 1, 0xA8834A, STALA, EKRAN, 1, "", 1, 0,                \
      "ze strefy próbnej", "", K1_ZGODA_INTERNET | K1_ZGODA_GLOSNIKI | K1_ZGODA_MIKROFON | K1_ZGODA_ROZMOWY, WYDANIE, "", 0) \
    X(OGOLNA, 2, 20, 301, "przegladarka", "Przeglądarka", "Ogólna", 1536, K1_STREFA_PROCESORY_MAKS, 0x5F8A6A, STALA, \
      PRZEGLADARKA, 0, "Strony internetowe", 1, 1, "z przeglądarki", "baza",                 \
      K1_ZGODA_INTERNET | K1_ZGODA_GLOSNIKI | K1_ZGODA_MIKROFON, WYDANIE, "", 0)                                \
    X(BANK, 3, 21, 302, "przegladarka", "Przeglądarka", "Bank", 1536, K1_STREFA_PROCESORY_MAKS, 0x4A6FA5, STALA,     \
      PRZEGLADARKA, 0, "", 1, 0, "z przeglądarki", "baza", K1_ZGODA_INTERNET | K1_ZGODA_GLOSNIKI | K1_ZGODA_MIKROFON,  \
      WYDANIE, "", 0)                                                                                           \
    X(PRYWATNA, 4, 22, 303, "przegladarka", "Przeglądarka", "Prywatna", 1536, K1_STREFA_PROCESORY_MAKS, 0x8B6AA8,     \
      JEDNORAZOWA, PRZEGLADARKA, 0, "", 1, 0, "z przeglądarki", "baza",                                         \
      K1_ZGODA_INTERNET | K1_ZGODA_GLOSNIKI | K1_ZGODA_MIKROFON, WYDANIE, "", 0)                                \
    X(POBIERANIE, 5, 23, 304, "", "Pobieranie aktualizacji", "", 384, 1, 0x8D8A84, JEDNORAZOWA, AKTUALIZACJE, 0, "", \
      0, 0, "ze strefy pobierania", "baza", K1_ZGODA_HOSTY, WYDANIE, "", 0)                                     \
    X(APLIKACJA_PROBNA, 6, 25, 305, "aplikacja-probna", "Aplikacja próbna", "", 128, 1, 0x6A8D8A, JEDNORAZOWA, EKRAN, \
      1, "Aplikacja ze Sklepu do testów", 1, 0, "z aplikacji próbnej", "baza", 0, SKLEP, "Strefa próbna jako aplikacja ze Sklepu (tylko testy)", 0) \
    X(DISCORD, 7, 27, 306, "discord", "Discord", "", 768, K1_STREFA_PROCESORY_MAKS, 0x5865F2, STALA, DISCORD, 0,       \
      "Czat i serwery", 1, 0, "z Discorda", "baza",                                     \
      K1_ZGODA_INTERNET | K1_ZGODA_GLOSNIKI | K1_ZGODA_MIKROFON | K1_ZGODA_ROZMOWY, SKLEP,                        \
      "Czat i serwery Discorda. Przy pierwszym uruchomieniu K1 pobiera Discorda od jego twórców (ok. 100 MB), potem każdą nową wersję.", 100)

/* 0.10.9 step 2 (ADR 0049 pkt 2): the film decoder of each zone — derived from the zone's row: its own UID
 * (K1_UID_FILMY_STREF + the zone's number) and profile (K1_PROFIL_FILMY + the number: its sandbox KLATKA_FILMY, its own
 * cgroup filmy-<nr>, the zone's memory counts it), program filmy; nadzorca starts it with its zone (filmy.c). It owns no
 * data in skarbiec, so its profile number may move when a zone is added. */
#define K1_UID_FILMY_STREF 400
/* 0.10.9 step 5 (ADR 0049 pkt 7): the graphics broker of each zone — the same way: UID K1_UID_POSREDNIK_STREF + the
 * number, profile K1_PROFIL_POSREDNIK + the number (KLATKA_POSREDNIK, cgroup posrednik-<nr>), program posrednik. */
#define K1_UID_POSREDNIK_STREF 410
#define K1_X_UID_S(n, profil, uid, ...) K1_UID_##n = uid,
#define K1_X_UID_A(n, apl, profil, uid, ...) K1_UID_##n = uid,
#define K1_X_UID_Z(n, nr, profil, uid, ...) K1_UID_STREFA_##n = uid,
#define K1_X_UID_F(n, nr, ...) K1_UID_FILMY_##n = K1_UID_FILMY_STREF + nr,
#define K1_X_UID_P(n, nr, ...) K1_UID_POSREDNIK_##n = K1_UID_POSREDNIK_STREF + nr,
enum k1_uid { K1_SYSTEM(K1_X_UID_S) K1_APLIKACJE(K1_X_UID_A) K1_STREFY(K1_X_UID_Z) K1_STREFY(K1_X_UID_F)
                  K1_STREFY(K1_X_UID_P) };

/* Roles of clients of the screen process (who is on the other end of a channel). */
enum k1_rola {
    K1_ROLA_BRAK = 0,      /* not a client of ekran (K1_SYSTEM: skarbiec, the services nadzorca starts on request) */
    K1_ROLA_WEJSCIE = 1,   /* input events (k1_zdarzenie) */
    K1_ROLA_POWLOKA = 2,   /* the desktop shell (gui): panels, window list, launching apps */
    K1_ROLA_APLIKACJA = 3, /* a native application: windows only */
    K1_ROLA_LOGOWANIE = 4, /* the boot password screen: one full-screen panel, gets every key */
    K1_ROLA_STREFA = 5,    /* the VMM of a zone (0.10.0, ADR 0042): one window, its frame and mark drawn by ekran */
    K1_ROLA_TEST = 6,      /* 0.10.2 step 2 (ADR 0045): the test program (test image only, through TEST_POLACZ) — no
                            * surfaces; asks what is on the screen (OPIS_PYTANIE) */
};
#define K1_ROLA_MAKS 6

/* Native applications: only the number travels between gui, nadzorca and ekran. */
#define K1_X_APL(n, apl, ...) K1_APL_##n = apl,
#define K1_X_LICZ(...) +1
enum k1_aplikacja { K1_APLIKACJE(K1_X_APL) };
enum { K1_APL_MAKS = 0 K1_APLIKACJE(K1_X_LICZ) }; /* numbered 1..K1_APL_MAKS (checked in k1_uslugi.c) */

/* Zones: only the number travels between gui, nadzorca and ekran. */
#define K1_X_STREFA(n, nr, ...) K1_STREFA_##n = nr,
enum k1_strefa_nr { K1_STREFY(K1_X_STREFA) };
enum { K1_STREFY_MAKS = 0 K1_STREFY(K1_X_LICZ) }; /* numbered 1..K1_STREFY_MAKS (checked in k1_uslugi.c) */
enum k1_trwalosc { K1_JEDNORAZOWA = 0, K1_STALA = 1 };
#define K1_STREFA_CEL_MAKS 95 /* 0.10.5: what the download zone downloads, its VMM's argv[4] (src/strefa/lacznik.h) */

/* A zone's row as a structure (k1_strefa). */
struct k1_strefa_opis {
    int nr, profil, uid;
    const char *obraz, *tytul, *sesja;
    unsigned pamiec_mib, procesory;
    unsigned kolor;          /* 0xRRGGBB */
    int trwalosc;            /* K1_JEDNORAZOWA / K1_STALA */
    int ikona;               /* K1_IK_* (k1_rysuj.h) */
    int log_goscia;
    int okno;                /* 1: a window at ekran; 0: none (the download zone) */
    int grafika;             /* 0.10.9 step 6 (D5): fast graphics (and films) on by default in its session */
    const char *baza;        /* 0.14.0 step 1: its base image ("": `obraz` is the whole image) */
    unsigned zgody;          /* 0.14.0 step 1: K1_ZGODA_* */
    int zrodlo;              /* 0.14.0 step 1b: K1_OBRAZ_WYDANIE / K1_OBRAZ_SKLEP */
    const char *opis;        /* 0.14.0 step 1b: its description in the Sklep ("": a zone of the release) */
    const char *menu;        /* its line in the Start menu ("": none) — the Sklep shows it under the name */
    unsigned paczka_mib;     /* the Sklep: about how many MB it downloads itself at its first opening (its maker's package,
                              * ADR 0070; 0: nothing) — the Sklep says it beside "Zainstaluj" */
};
/* 0.14.0 step 1b (ADR 0066 pkt 4): where a zone's image comes from — its row's column */
enum k1_zrodlo_obrazu { K1_OBRAZ_WYDANIE = 0, K1_OBRAZ_SKLEP = 1 };
/* 1: the zone's row gives it permission `zgoda` (K1_ZGODA_*); 0 also for no zone. */
static inline int k1_strefa_moze(const struct k1_strefa_opis *z, unsigned zgoda)
{
    return z != (const struct k1_strefa_opis *)0 && (z->zgody & zgoda) != 0;
}
/* 1: zone `nr`'s image comes from the Sklep (0.14.0 step 1b; inline: the checks of messages link no table). */
#define K1_X_ZE_SKLEPU(n_, nr_, profil_, uid_, obraz_, tytul_, sesja_, pamiec_, procesory_, kolor_, trwalosc_, ikona_, \
                       log_, menu_, okno_, grafika_, poch_, baza_, zgody_, zrodlo_, opis_, paczka_)          \
    || (nr == (nr_) && K1_OBRAZ_##zrodlo_ == K1_OBRAZ_SKLEP)
static inline int k1_strefa_ze_sklepu(int nr)
{
    return 0 K1_STREFY(K1_X_ZE_SKLEPU);
}
/* 1: `profil` is the profile of a zone's VMM (the owner of its disk in skarbiec, 0.10.0 step 5). */
#define K1_X_PROFIL_STREFY(n, nr, profil, ...) || p == (profil)
static inline int k1_profil_strefy(int p)
{
    return 0 K1_STREFY(K1_X_PROFIL_STREFY);
}
/* The zone with number `nr` (1..K1_STREFY_MAKS), or NULL. */
const struct k1_strefa_opis *k1_strefa(int nr);
/* 0.14.0 (porządki): the words of zone nr's permissions, in the table's order ("internetu", "głośników"…, K1_ZGODY);
 * how many (at most maks) — the Sklep and Ustawienia → Aplikacje say "Ma dostęp do: …" with them */
int k1_zgody_slowa(int nr, const char **slowa, int maks);
/* The zone whose VMM has profile `profil`, or NULL. */
const struct k1_strefa_opis *k1_strefa_profilu(int profil);

/* Sandbox profiles the supervisor knows (also used for test probes in the test image). */
#define K1_X_PROFIL_S(n, profil, ...) K1_PROFIL_##n = profil,
#define K1_X_PROFIL_A(n, apl, profil, ...) K1_PROFIL_##n = profil,
#define K1_X_PROFIL_Z(n, nr, profil, ...) K1_PROFIL_STREFA_##n = profil,
#define K1_X_PROFIL_F(n, nr, ...) K1_PROFIL_FILMY_##n = K1_PROFIL_FILMY + nr, /* 0.10.9 step 2: the zone's film decoder */
#define K1_X_PROFIL_P(n, nr, ...) K1_PROFIL_POSREDNIK_##n = K1_PROFIL_POSREDNIK + nr, /* 0.10.9 step 5: its broker */
enum k1_profil_nr { K1_SYSTEM(K1_X_PROFIL_S) K1_APLIKACJE(K1_X_PROFIL_A) K1_STREFY(K1_X_PROFIL_Z) K1_STREFY(K1_X_PROFIL_F)
                        K1_STREFY(K1_X_PROFIL_P) };
enum { K1_PROFIL_MAKS = 0 K1_SYSTEM(K1_X_LICZ) K1_APLIKACJE(K1_X_LICZ) K1_STREFY(K1_X_LICZ) K1_STREFY(K1_X_LICZ)
                           K1_STREFY(K1_X_LICZ) }; /* 1..MAKS */
/* The zone whose film decoder has profile `p` (1..K1_STREFY_MAKS), or 0. */
static inline int k1_profil_filmow(int p)
{
    return p > K1_PROFIL_FILMY && p <= K1_PROFIL_FILMY + K1_STREFY_MAKS ? p - K1_PROFIL_FILMY : 0;
}
/* The zone whose graphics broker has profile `p` (1..K1_STREFY_MAKS), or 0 (0.10.9 step 5). */
static inline int k1_profil_posrednika(int p)
{
    return p > K1_PROFIL_POSREDNIK && p <= K1_PROFIL_POSREDNIK + K1_STREFY_MAKS ? p - K1_PROFIL_POSREDNIK : 0;
}

/* A profile's program name ("zegar") and the name Zasoby shows for it; NULL outside 1..K1_PROFIL_MAKS. */
const char *k1_profil_program(int profil);
const char *k1_profil_nazwa(int profil);
/* The application with that number: its profile, or 0; its UID, or 0. */
int k1_apl_profil(int apl);
int k1_apl_uid(int apl);

/* Exit code of a service that hit a forbidden system call (seccomp, k1_klatka_w_usludze). */
#define K1_KOD_SECCOMP 159

#endif
