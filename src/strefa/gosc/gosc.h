/* K1 gosc — the program of the test zone (0.10.0 step 1, ADR 0042): /init of the zone image, run by the zone kernel
 * INSIDE the micro machine (not in K1). Our code, static with musl and the flags of SPEC §11, but no K1 sandbox: the
 * whole machine is its sandbox. It draws a pattern on the guest's display (virtio-gpu, a "dumb" buffer), counts keys
 * and clicks from the guest's input devices and draws them, says "gotowa" to the VMM on the vsock control channel and
 * ends when the VMM says "zamknij". Its lines on the console (hvc0) go to K1's log in the test zone only — counts,
 * never key codes (invariant 8). With k1.tryb=N on its command line it is a HOSTILE guest instead (zlosliwy.c): it
 * drives a device of the VMM itself and breaks its queue — the VMM must end this machine, K1 must live on. */
#ifndef K1_GOSC_H
#define K1_GOSC_H

#include <stdint.h>
#include <sys/types.h>

#define GOSC_TAG "K1-GOSC"

void loguj(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

/* obraz.c — the display */
int obraz_start(void);                  /* 0, or -1 (logged) */
void obraz_rysuj(unsigned klawisze, unsigned klikniecia, int32_t x, int32_t y); /* pointer x, y in 0..32767 */
int obraz_zmiany_fd(void);              /* 0.10.5 step 4: readable when K1 gave the display a new size (-1: none) */
int obraz_zmiana(void);                 /* 1: a new size (draw again) */
int obraz_rozmiar(uint32_t *w, uint32_t *h); /* 0.10.11 step 2: the display's size; -1: no display */

/* dzwiek.c (0.12.0 step 3): TRYB_DZWIEK — a tone through virtio-snd, then the end */
#define TON_S 40 /* TRYB_DZWIEK */
void dzwiek_ton(int sekundy);
void zlosliwy_dzwiek(void); /* zlosliwy.c: TRYB_DZWIEK_ZLY — a format K1 refuses, then a request with no room for its answer */

/* warstwa.c (0.14.0 step 1, ADR 0066): the application's layer over the base image, as the new root — 0 (also: no layer),
 * -1 (logged: the machine ends — the application would not be there) */
int warstwa_naloz(void);
int dysk_o_id(const char *id, char *urz, size_t n); /* the virtio disk with that id ("/dev/vdX" into urz): 1, 0 none */

/* sesja.c, sesja_petla.c — a session with a window (0.14.0 step 3: split from przegladarka.c): the program of the session
 * (the browser, an application from the Sklep) runs as SESJA_UZYTKOWNIK with its home SESJA_DOM */
#define SESJA_UZYTKOWNIK 1000
#define SESJA_DOM "/home/k1"
#define SESJA_POBRANE SESJA_DOM "/Pobrane" /* the folder of downloads the agent watches (strefy/przegladarka/k1.js) */
#define SESJA_Z_K1 SESJA_DOM "/Z K1"       /* 0.11.0 step 3: files from Pliki ("Wyślij do…", "Otwórz w…") */
struct sesja {
    int ster, dysk, grafika; /* ster: the control channel (-1: none); dysk: the home on the session's disk */
    int okno[2];             /* the compositor's lines */
    pid_t komp;
    int pasek;               /* 0.15.0: the application's own top bar the compositor hides, px (0: none) */
};
int sesja_kompozytor_jest(void);        /* 1: the image has the compositor */
void sesja_przygotuj(struct sesja *s, int ster, int wykonywalny); /* "etap start", tmpfs, the home (wykonywalny: without
                                          * noexec — an application from the Sklep), the loopback, the sound nodes */
void sesja_kompozytor(struct sesja *s); /* the relay, the agent, the compositor (waits for its socket) */
pid_t sesja_uruchom(const char *program, char *const argv[], char *const env[], uid_t uid, int fd3); /* fd3 -1: none */
int sesja_katalog(const char *sciezka); /* a folder of the user (0700): 0, -1 (logged) */
int sesja_z_linii(const char *opcja);   /* 1: `opcja` (" k1.grafika=1") is on the kernel's command line */
int sesja_karta_dla_uzytkownika(void);  /* 0.15.5: /dev/dri/renderD* for SESJA_UZYTKOWNIK; how many nodes */
void sesja_petla(struct sesja *s, pid_t glowny, int zamknij_okna_ms); /* until the program ends or the VMM closes */
void sesja_koniec(struct sesja *s);     /* every process killed, the session's disk unmounted */
void katalog_tmpfs(const char *gdzie, const char *opcje, uid_t wlasciciel); /* a tmpfs mounted there */
void petla_zwrotna(void);               /* the loopback up (the relay listens on 127.0.0.1) */
/* rozmowy.c (0.14.0 step 4, ADR 0071): the card k1udp of a zone with voice calls (" k1.rozmowy=1"): its TUN
 * descriptor for the relay, -1 without (logged when it fails) */
int rozmowy_karta(void);

/* przegladarka.c — the browser zone (0.10.0 step 2): the image has the compositor and the browser */
int przegladarka_jest(void);
void przegladarka(int ster);            /* returns when the machine should end */

/* aplikacja.c — the program that starts an application from the Sklep (0.14.0 step 3, ADR 0070): k1.aplikacja=<obraz>
 * from the VMM names its row of K1_APL_STREFY; the application's package from its maker's site (rozpakuj.h), then the
 * application in a session */
int aplikacja_jest(void);               /* 1: this machine is such an application */
void aplikacja(int ster, int test);     /* returns when the machine should end; test: the test server of test-sklep */

/* pobieranie.c — the download zone (0.10.5 step 2, ADR 0046): one file over HTTPS (curl) to K1 */
int pobieranie_cel(char *cel, size_t n); /* 1: k1.pobierz=<what> on the command line (copied into cel) */
void pobieranie(const char *cel, int test); /* returns when the download ended (either way) */

/* pamiec.c — the zone's memory (0.10.0 step 3): compressed swap, who goes first when memory runs out */
void pamiec_zram(void);                 /* logged either way */
unsigned long pamiec_zabite(void);      /* the guest kernel's count of OOM kills */
void pamiec_liczniki(int ster);         /* "liczniki …" to the VMM (0.10.1 step 1): memory, zram, OOM kills */
void pamiec_chron(pid_t glowny);        /* the browser's main process goes last */
void pamiec_kolejnosc(uid_t uid, pid_t glowny); /* every other process of uid goes first */

/* dysk.c — the disk of a zone that remembers (0.10.0 step 5): the virtio disk "k1-strefa-dane" (0.14.0 step 1: by its
 * id, not as /dev/vdb — a layer is another disk), ext4 */
int dysk_montuj(const char *gdzie, int wykonywalny); /* 0: mounted (wykonywalny: without noexec); -1: none (a zone that
                                        * forgets) or it failed (logged) */
void dysk_odmontuj(const char *gdzie);  /* synced and unmounted */
int dysk_licznik(const char *gdzie);    /* the test zone: the counter of starts on the disk, +1; logged */
void dysk_zamkniecie(const char *gdzie); /* the test zone, when it closes: "zamkniecie" on the disk, synced; logged */

/* zlosliwy.c — hostile modes (k1.tryb=1..4, 6..8, the test image only); TRYB_DYSK (5): an honest guest that counts its
 * start on the disk and ends by itself (test-strefa: the zone remembers; after "Wyczyść dane sesji" it starts from 1);
 * 0.10.1 step 2: 6..8 hostile to the balloon (a page outside memory, a block not of whole pages, a list too long),
 * TRYB_PAMIEC (9): an honest guest that takes memory and gives it back (pamiec.c) */
enum { TRYB_ZWYKLY = 0, TRYB_ZLY_ADRES = 1, TRYB_PETLA = 2, TRYB_DLUGOSC = 3, TRYB_ZAPIS_RO = 4, TRYB_MAKS = 4,
       TRYB_DYSK = 5, TRYB_BALON_STRONA = 6, TRYB_BALON_BLOK = 7, TRYB_BALON_LISTA = 8, TRYB_PAMIEC = 9,
       TRYB_ROZDZIELACZ = 10 /* 0.10.1 step 3: as TRYB_ZWYKLY; nadzorca's rozdzielacz decides its balloon */,
       TRYB_OKNO = 11 /* 0.10.2 step 1: as TRYB_ZWYKLY, but "etap start" first and "etap okno" OKNO_PO_S later (the
                       * start screen stays between); closing takes ZAMYKANIE_S, as a browser that saves its session */,
       TRYB_AKTUALIZACJA = 12 /* 0.10.5 step 2: the download zone in the test of updates (pobieranie.c) */,
       TRYB_MOST = 13 /* 0.10.5 step 5: the test of Raptor Bridge (most.c, most_fazy.c), then the end */,
       TRYB_VSOCK_KREDYT = 14, TRYB_VSOCK_ADRES = 15 /* 0.10.5 step 5: hostile to vsock (zlosliwy_vsock.c) */,
       TRYB_GRAFIKA = 16, TRYB_GRAFIKA_ZLA = 17 /* 0.10.9 step 6: fast graphics, honest / hostile (grafika.c) */,
       TRYB_POBRANIE = 18, TRYB_POBRANIE_ZLE = 19 /* 0.11.0 step 2: files into Pliki, honest / hostile (pobrane.c) */,
       TRYB_ODBIOR = 20 /* 0.11.0 step 3: files from K1 and their changed versions back (odbior.c) */,
       TRYB_DZWIEK = 21, TRYB_DZWIEK_ZLY = 22 /* 0.12.0 step 3: a tone (dzwiek.c) / hostile to the sound card (zlosliwy.c) */,
       TRYB_FILMY = 23, TRYB_FILMY_ZLE = 24 /* 0.13.2 step 3: the film context, honest / hostile (filmy.c) */,
       TRYB_MIKROFON = 25, TRYB_MIKROFON_BEZ = 26 /* 0.13.5 step 2: the microphone / NEGATIVE: none (mikrofon.c) */,
       TRYB_SKLEP = 27 /* 0.14.0 step 1b: the test application from the Sklep (sklep.c) */,
       TRYB_APLIKACJA = 28 /* 0.14.0 step 3: an application's starting program with the test server (aplikacja.c) */ };
#define OKNO_PO_S 8
#define ZAMYKANIE_S 6
int zlosliwy(int tryb);                 /* returns only when the VMM did not stop the machine */
void zlosliwy_vsock(int tryb);          /* TRYB_VSOCK_*: the same, for vsock (0.10.5 step 5) */
void grafika(int zla);                  /* TRYB_GRAFIKA*: the bridge of fast graphics (grafika.c), then the end */
int grafika_zacznij(void);              /* grafika.c: a DRM context with its shared memory, as Mesa: 0, or -1 (logged) */
uint32_t grafika_bufor(uint32_t blob, uint64_t dl, uint32_t *res); /* a buffer of the card: its handle, *res; 0: none */
void *grafika_mapuj(uint32_t uchwyt, uint64_t dl);                 /* mapped into our memory, NULL: not */
void filmy(int zle);                    /* TRYB_FILMY*: the film context (filmy.c, 0.13.2 step 3), then the end */
void mikrofon(int bez);                 /* TRYB_MIKROFON*: record / no input (mikrofon.c, 0.13.5 step 2) */
void sklep_proba(void);                 /* TRYB_SKLEP: the test application's layer, network, sound (sklep.c, 0.14.0) */
void pobrane(int zle);                  /* TRYB_POBRANIE*: the files port (pobrane.c), then the end */
uint8_t pobrane_wzor(uint64_t i);       /* byte i of the honest file's pattern */
void odbior(void);                      /* TRYB_ODBIOR (odbior.c), then the end */
void pamiec_proba(void);                /* TRYB_PAMIEC: takes and frees memory (pamiec.c), then ends */
void pamiec_podreczna(void);            /* TRYB_ROZDZIELACZ: the disk read into the page cache (0.10.1 step 3) */

#endif
