/* K1 gosc — the program that starts an application from the Sklep in its zone (0.14.0 step 3, ADR 0070; aplikacja.h).
 * The zone's image is the base image with the application's layer (its libraries — no files of the application: ADR
 * 0064 pkt 5); k1.aplikacja=<obraz> on the command line (the VMM, from the row of K1_STREFY) names its row of
 * K1_APL_STREFY. At every start, in a session as the browser's (sesja.c — the home on the session's disk, the relay, the
 * agent, the compositor): the newest package from the maker's site when it is newer than the one on the disk
 * (aplikacja_paczka.c; K1's start screen shows "Pobieram: Discord… N %" from "etap pobieranie N"), the settings K1 needs
 * written once, then the program as user 1000 until it ends or the VMM closes the machine (sesja_petla). No package on
 * the disk and no answer from the maker (the first start without the network): K1's start screen says the application
 * needs the internet the first time ("etap bez-sieci"), and the program asks again every BEZ_SIECI_S seconds. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"

#define BEZ_SIECI_S 10

#define X_WIERSZ(o, ad, h, pl, kat, pr, ust, tr, ms, pa) { o, ad, h, pl, kat, pr, ust, tr, ms, pa },
static const struct apl_strefy apl_strefy[] = { K1_APL_STREFY(X_WIERSZ) };

/* The row named by k1.aplikacja=<obraz> on the kernel's command line, or NULL. */
static const struct apl_strefy *wiersz(void)
{
    char b[2048], n[64];
    const char *p;
    ssize_t r;
    size_t i;
    int fd = open("/proc/cmdline", O_RDONLY | O_CLOEXEC);
    if (fd < 0)
        return NULL;
    r = read(fd, b, sizeof b - 1);
    close(fd);
    if (r <= 0)
        return NULL;
    b[r] = '\0';
    if ((p = strstr(b, " k1.aplikacja=")) == NULL)
        return NULL;
    p += 14;
    for (i = 0; i + 1 < sizeof n && p[i] != '\0' && p[i] != ' ' && p[i] != '\n'; i++)
        n[i] = p[i];
    n[i] = '\0';
    for (i = 0; i < sizeof apl_strefy / sizeof apl_strefy[0]; i++)
        if (strcmp(apl_strefy[i].obraz, n) == 0)
            return &apl_strefy[i];
    return NULL;
}

int aplikacja_jest(void)
{
    return wiersz() != NULL && sesja_kompozytor_jest();
}

/* The settings file of the row under the home, written once (the user's own changes then stay): its folders too. */
static void ustawienia(const struct apl_strefy *a)
{
    char p[200], *k;
    int fd;
    if (a->ustawienia[0] == '\0')
        return;
    snprintf(p, sizeof p, SESJA_DOM "/%s", a->ustawienia);
    for (k = strchr(p + strlen(SESJA_DOM) + 1, '/'); k != NULL; k = strchr(k + 1, '/')) {
        *k = '\0';
        sesja_katalog(p);
        *k = '/';
    }
    fd = open(p, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0) {
        if (errno != EEXIST)
            loguj("aplikacja: ustawienia: %s", strerror(errno));
        return;
    }
    if (write(fd, a->ustawienia_tresc, strlen(a->ustawienia_tresc)) != (ssize_t)strlen(a->ustawienia_tresc) ||
        fchown(fd, SESJA_UZYTKOWNIK, SESJA_UZYTKOWNIK) != 0)
        loguj("aplikacja: ustawienia: %s", strerror(errno));
    close(fd);
    loguj("aplikacja: ustawienia K1 zapisane (pierwszy start)");
}

/* No package and no answer: "etap bez-sieci" once, then again every BEZ_SIECI_S s until there is one — APL_JEST — or
 * the VMM closes the machine — APL_ZAMKNIJ. */
static int czekaj_na_siec(struct apl_pobieranie *p)
{
    int r;
    loguj("aplikacja: pierwszy start bez sieci — czekam");
    if (p->ster >= 0 && write(p->ster, "etap bez-sieci\n", 15) != 15)
        loguj("kanał sterujący: zapis nieudany");
    for (;;) {
        struct pollfd f = { p->ster, POLLIN, 0 };
        if (poll(&f, p->ster >= 0, BEZ_SIECI_S * 1000) > 0) {
            char b[64];
            ssize_t n = read(p->ster, b, sizeof b - 1);
            if (n <= 0 || (b[n] = '\0', strstr(b, "zamknij") != NULL))
                return APL_ZAMKNIJ;
            continue;
        }
        if ((r = apl_odswiez(p)) != APL_BRAK)
            return r;
    }
}

void aplikacja(int ster, int test)
{
    static char *const env[] = { "PATH=/usr/bin", "HOME=" SESJA_DOM, "XDG_CONFIG_HOME=" SESJA_DOM "/.config",
                                 "XDG_RUNTIME_DIR=/run/k1", "WAYLAND_DISPLAY=wayland-0", "XDG_SESSION_TYPE=wayland",
                                 "ELECTRON_OZONE_PLATFORM_HINT=wayland", "LANG=C.UTF-8", "GSETTINGS_BACKEND=memory",
                                 /* the relay's HTTP CONNECT (przekaznik/http.c): Discord's updater knows no SOCKS5;
                                  * Chromium takes the same from the environment */
                                 "HTTPS_PROXY=http://127.0.0.1:1081", "HTTP_PROXY=http://127.0.0.1:1081",
                                 "https_proxy=http://127.0.0.1:1081", "http_proxy=http://127.0.0.1:1081",
                                 "NO_PROXY=127.0.0.1,localhost", "no_proxy=127.0.0.1,localhost",
                                 NULL }; /* no D-Bus in the zone: GSettings not in dconf */
    const struct apl_strefy *a = wiersz();
    struct apl_pobieranie p = { a, test, ster, "" };
    struct sesja s;
    char program[300];
    char *argv[] = { NULL, "--ozone-platform=wayland", NULL, NULL };
    pid_t pid;
    int r;
    sesja_przygotuj(&s, ster, 1); /* its home exec: the application runs from it (aplikacja_paczka.c, its updater) */
    s.pasek = a->pasek;           /* 0.15.0: its own top bar hidden by the compositor */
    sesja_kompozytor(&s); /* the relay first: the package comes through it */
    r = apl_odswiez(&p);
    if (r == APL_BRAK)
        r = czekaj_na_siec(&p);
    if (r != APL_JEST) {
        loguj("aplikacja: zamknięta przed startem");
        sesja_koniec(&s);
        return;
    }
    ustawienia(a);
    snprintf(program, sizeof program, "%s/%s", apl_katalog(a), a->program);
    argv[0] = (char *)a->program;
    argv[2] = s.grafika ? NULL : "--disable-gpu"; /* without fast graphics the processor draws (as the browser) */
    pid = sesja_uruchom(program, argv, env, SESJA_UZYTKOWNIK, -1);
    loguj("aplikacja %s uruchomiona (wersja %s)", a->obraz, p.wersja);
    sesja_petla(&s, pid, a->zamknij_ms);
    sesja_koniec(&s);
}
