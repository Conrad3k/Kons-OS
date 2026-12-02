/* K1 gosc — an application's package from its maker's site (0.14.0 step 3, ADR 0070 T7; aplikacja.h): the newest
 * version from the address of its row (curl through the relay — the zone's only way out; the answers' redirections
 * followed by us, each checked: https, one of the row's hosts), the package downloaded only when it is newer than the one
 * on the session's disk, read by rozpakuj.c (nothing written of a bad package), unpacked next to the old one and swapped
 * in one rename. Without the network or with a bad answer: the version on the disk. The log has versions and error
 * numbers, never an address. */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "aplikacja.h"
#include "gosc.h"
#include "rozpakuj.h"

#define CURL "/usr/bin/curl"
#define PRZEKAZNIK_ADRES "127.0.0.1:1080"
#define ADRES_TESTU "https://10.0.2.2:8443/"
#define HOST_TESTU "10.0.2.2:8443"
#define PACZKA "/tmp/k1-paczka"
#define NAGLOWKI "/tmp/k1-naglowki"
#define SKOKI_MAKS 4 /* redirections followed */

static char sciezka[160];

const char *apl_katalog(const struct apl_strefy *a)
{
    snprintf(sciezka, sizeof sciezka, SESJA_DOM "/.k1/%s/obecna", a->obraz);
    return sciezka;
}

static int host_dobry(const char *hosty, const char *h, size_t dl)
{
    const char *p = hosty;
    while (*p) {
        size_t n = strcspn(p, " ");
        if (dl == n && memcmp(h, p, n) == 0)
            return 1;
        if (dl > n + 1 && h[dl - n - 1] == '.' && memcmp(h + dl - n, p, n) == 0)
            return 1;
        p += n;
        while (*p == ' ')
            p++;
    }
    return 0;
}

int apl_adres_dobry(const struct apl_strefy *a, const char *adres, int test)
{
    const char *h = adres + 8;
    size_t dl, i;
    if (strncmp(adres, "https://", 8) != 0 || strlen(adres) >= APL_ADRES_MAKS)
        return 0;
    for (i = 0; adres[i]; i++)
        if ((unsigned char)adres[i] <= 0x20 || (unsigned char)adres[i] >= 0x7f)
            return 0;
    dl = strcspn(h, "/");
    if (h[dl] != '/')
        return 0;
    if (test)
        return dl == strlen(HOST_TESTU) && memcmp(h, HOST_TESTU, dl) == 0;
    for (i = 0; i < dl; i++)
        if (!((h[i] >= 'a' && h[i] <= 'z') || (h[i] >= '0' && h[i] <= '9') || h[i] == '.' || h[i] == '-'))
            return 0;
    return host_dobry(a->hosty, h, dl);
}

int apl_wersja_z_adresu(const struct apl_strefy *a, const char *adres, char *w)
{
    size_t dl = strlen(adres), dp = strlen(a->plik), i, od;
    int cyfra = 0;
    if (dl < dp + 3 || strcmp(adres + dl - dp, a->plik) != 0 || adres[dl - dp - 1] != '/' || strchr(adres, '?'))
        return 0;
    i = dl - dp - 1; /* the '/' before the file: the version is the part before it */
    od = i;
    while (od > 0 && adres[od - 1] != '/')
        od--;
    if (i - od == 0 || i - od > APL_WERSJA_MAKS)
        return 0;
    for (size_t k = od; k < i; k++) {
        if (adres[k] != '.' && (adres[k] < '0' || adres[k] > '9'))
            return 0;
        cyfra |= adres[k] != '.';
    }
    if (!cyfra || adres[od] == '.' || adres[i - 1] == '.')
        return 0;
    memcpy(w, adres + od, i - od);
    w[i - od] = '\0';
    return 1;
}

/* curl as the session's user (through the relay), its output into `wyj` (NULL: none). Its exit code, or -1. */
static int curl(char *const *argv, char *wyj, size_t n, pid_t *pid_out)
{
    static char *const env[] = { "PATH=/usr/bin", NULL };
    int p[2] = { -1, -1 }, st;
    pid_t pid;
    if (wyj != NULL && pipe2(p, O_CLOEXEC) != 0)
        return -1;
    pid = fork();
    if (pid == 0) {
        if (p[1] >= 0 && dup2(p[1], 1) != 1)
            _exit(126);
        if (setgid(SESJA_UZYTKOWNIK) != 0 || setuid(SESJA_UZYTKOWNIK) != 0)
            _exit(126);
        execve(CURL, argv, env);
        _exit(127);
    }
    if (p[1] >= 0)
        close(p[1]);
    if (pid < 0) {
        if (p[0] >= 0)
            close(p[0]);
        return -1;
    }
    if (pid_out != NULL) { /* the caller waits (the download: its progress) */
        *pid_out = pid;
        return 0;
    }
    if (wyj != NULL) {
        size_t m = 0;
        ssize_t r;
        while (m + 1 < n && (r = read(p[0], wyj + m, n - 1 - m)) > 0)
            m += (size_t)r;
        wyj[m] = '\0';
        close(p[0]);
    }
    if (waitpid(pid, &st, 0) != pid)
        return -1;
    return WIFEXITED(st) ? WEXITSTATUS(st) : -1;
}

/* The address of the newest package (the redirections followed one by one, each checked): 1 and the version, 0 none. */
static int najnowsza(const struct apl_pobieranie *p, char *adres, char *wersja)
{
    char b[APL_ADRES_MAKS + 16];
    if (p->test)
        snprintf(adres, APL_ADRES_MAKS, ADRES_TESTU "%s/najnowsza", p->a->obraz);
    else
        snprintf(adres, APL_ADRES_MAKS, "%s", p->a->adres);
    for (int i = 0; i < SKOKI_MAKS; i++) {
        char *argv[] = { "curl", "-sS", "--proto", "=https", "--max-time", "30", "--socks5-hostname", PRZEKAZNIK_ADRES,
                         "-o", "/dev/null", "--max-filesize", "1048576", "-w", "%{redirect_url}",
                         p->test ? "-k" : "-q", adres, NULL }; /* an answer, not a file: at most 1 MiB of it */
        int kod = curl(argv, b, sizeof b, NULL);
        if (kod != 0) {
            loguj("aplikacja: pytanie o najnowszą wersję — curl %d", kod);
            return 0;
        }
        if (b[0] == '\0') { /* an answer with no redirection (404, an error page): no package named */
            loguj("aplikacja: producent nie wskazał paczki");
            return 0;
        }
        if (!apl_adres_dobry(p->a, b, p->test)) {
            loguj("aplikacja: odpowiedź z nieznanego adresu — odrzucona");
            return 0;
        }
        snprintf(adres, APL_ADRES_MAKS, "%s", b);
        if (apl_wersja_z_adresu(p->a, adres, wersja))
            return 1;
    }
    loguj("aplikacja: za dużo przekierowań");
    return 0;
}

/* Content-Length of the latest answer in curl's header file (0: not yet). */
static unsigned long long dlugosc(void)
{
    char b[4096];
    unsigned long long v = 0;
    int fd = open(NAGLOWKI, O_RDONLY | O_CLOEXEC);
    ssize_t n = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
    if (fd >= 0)
        close(fd);
    if (n <= 0)
        return 0;
    b[n] = '\0';
    for (char *l = b; (l = strcasestr(l, "content-length:")) != NULL; l += 15)
        v = strtoull(l + 15, NULL, 10);
    return v;
}

/* The package into PACZKA, its progress to the VMM: 0, -1 (failed), APL_ZAMKNIJ. */
static int pobierz(const struct apl_pobieranie *p, const char *adres)
{
    char *argv[] = { "curl", "-sS", "--fail", "--proto", "=https", "--max-time", "900", "--max-filesize", "67108864",
                     "--socks5-hostname", PRZEKAZNIK_ADRES, "-D", NAGLOWKI, "-o", PACZKA, p->test ? "-k" : "-q",
                     (char *)adres, NULL };
    pid_t pid;
    int st, ostatni = -1;
    unlink(PACZKA);
    unlink(NAGLOWKI);
    if (curl(argv, NULL, 0, &pid) != 0)
        return -1;
    for (;;) {
        struct pollfd f = { p->ster, POLLIN, 0 };
        struct stat s;
        unsigned long long cale = dlugosc();
        if (waitpid(pid, &st, WNOHANG) == pid)
            break;
        if (poll(&f, p->ster >= 0, 200) > 0) {
            char b[64];
            ssize_t n = read(p->ster, b, sizeof b - 1);
            if (n <= 0 || (b[n] = '\0', strstr(b, "zamknij") != NULL)) {
                kill(pid, SIGKILL);
                waitpid(pid, NULL, 0);
                return APL_ZAMKNIJ;
            }
        }
        if (cale > 0 && stat(PACZKA, &s) == 0) {
            int pr = (int)((unsigned long long)s.st_size * 100 / cale);
            if (pr != ostatni && pr >= 0 && pr <= 100) {
                char l[40];
                int k = snprintf(l, sizeof l, "etap pobieranie %d\n", pr);
                if (p->ster >= 0 && write(p->ster, l, (size_t)k) != k)
                    loguj("kanał sterujący: zapis nieudany");
                ostatni = pr;
            }
        }
    }
    if (!WIFEXITED(st) || WEXITSTATUS(st) != 0) {
        loguj("aplikacja: pobieranie paczki — curl %d", WIFEXITED(st) ? WEXITSTATUS(st) : -1);
        return -1;
    }
    return 0;
}

/* Everything under folder `fd` (a folder of our own unpacking: only files and folders) removed, then `fd` closed. */
static void usun_wnetrze(int fd)
{
    DIR *d = fdopendir(fd);
    struct dirent *e;
    while (d != NULL && (e = readdir(d)) != NULL) {
        int s;
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0)
            continue;
        if (unlinkat(dirfd(d), e->d_name, 0) == 0)
            continue;
        s = openat(dirfd(d), e->d_name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        if (s >= 0) {
            usun_wnetrze(s);
            unlinkat(dirfd(d), e->d_name, AT_REMOVEDIR);
        }
    }
    if (d != NULL)
        closedir(d);
    else
        close(fd);
}

static void usun(const char *sciezka_)
{
    int fd = open(sciezka_, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd >= 0) {
        usun_wnetrze(fd);
        rmdir(sciezka_);
    }
}

static int zapisz_wpis(void *u, const struct rozp_wpis *w)
{
    int kat = *(int *)u, fd;
    size_t m = 0;
    if (w->katalog)
        return w->nazwa[0] == '\0' || mkdirat(kat, w->nazwa, 0755) == 0 ? 0 : -1;
    fd = openat(kat, w->nazwa, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, w->wykonywalny ? 0755 : 0644);
    if (fd < 0)
        return -1;
    while (m < w->dl) {
        ssize_t r = write(fd, w->dane + m, w->dl - m);
        if (r <= 0)
            break;
        m += (size_t)r;
    }
    if (fchmod(fd, w->wykonywalny ? 0755 : 0644) != 0 || fsync(fd) != 0)
        m = 0;
    close(fd);
    return m == w->dl ? 0 : -1;
}

/* PACZKA read and unpacked into <home>/.k1/<obraz>/nowa (made afresh): 0, or the reader's error (logged). */
static int rozpakuj_paczke(const struct apl_strefy *a, const char *nowa)
{
    int fd = open(PACZKA, O_RDONLY | O_CLOEXEC), kat, r;
    struct stat s;
    uint8_t *gz = NULL, *tar = NULL;
    size_t dl = 0, m = 0;
    if (fd < 0 || fstat(fd, &s) != 0 || s.st_size <= 0 || (unsigned long long)s.st_size > ROZP_GZ_MAKS ||
        (gz = malloc((size_t)s.st_size)) == NULL) {
        if (fd >= 0)
            close(fd);
        return ROZP_ZA_DUZA;
    }
    while (m < (size_t)s.st_size) {
        ssize_t n = read(fd, gz + m, (size_t)s.st_size - m);
        if (n <= 0)
            break;
        m += (size_t)n;
    }
    close(fd);
    unlink(PACZKA);
    r = m == (size_t)s.st_size ? rozpakuj_gzip(gz, m, ROZP_TAR_MAKS, &tar, &dl) : ROZP_GZIP;
    free(gz);
    if (r != ROZP_OK)
        return r;
    usun(nowa);
    if (mkdir(nowa, 0755) != 0 || (kat = open(nowa, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)) < 0) {
        free(tar);
        return ROZP_ODMOWA;
    }
    r = rozpakuj_tar(tar, dl, a->katalog, zapisz_wpis, &kat);
    free(tar);
    if (r == ROZP_OK && (fstatat(kat, a->program, &s, AT_SYMLINK_NOFOLLOW) != 0 || !S_ISREG(s.st_mode) ||
                         (s.st_mode & 0111) == 0))
        r = ROZP_NAZWA; /* no program in it */
    close(kat);
    return r;
}

/* The version on the disk (the file "wersja" next to "obecna"), checked as one from an address. */
static void wersja_z_dysku(const struct apl_strefy *a, char *w)
{
    char p[200], b[APL_WERSJA_MAKS + 2];
    int fd;
    ssize_t n;
    struct stat s;
    w[0] = '\0';
    snprintf(p, sizeof p, SESJA_DOM "/.k1/%s/wersja", a->obraz);
    fd = open(p, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    n = fd >= 0 ? read(fd, b, sizeof b - 1) : -1;
    if (fd >= 0)
        close(fd);
    if (n <= 0 || stat(apl_katalog(a), &s) != 0)
        return;
    b[n] = '\0';
    b[strcspn(b, "\n")] = '\0';
    if (strspn(b, "0123456789.") == strlen(b) && b[0] != '\0' && strlen(b) <= APL_WERSJA_MAKS)
        memcpy(w, b, strlen(b) + 1);
}

/* nowa → obecna (the old one removed), then the version file (written aside, renamed): 0, -1 */
static int zamien(const struct apl_strefy *a, const char *nowa, const char *wersja)
{
    char stara[200], plik[200], tmp[200];
    int fd, ok;
    snprintf(stara, sizeof stara, SESJA_DOM "/.k1/%s/stara", a->obraz);
    snprintf(plik, sizeof plik, SESJA_DOM "/.k1/%s/wersja", a->obraz);
    snprintf(tmp, sizeof tmp, "%s.nowa", plik);
    usun(stara);
    unlink(plik); /* first: a folder without its version is never taken for the newest */
    if (rename(apl_katalog(a), stara) != 0 && errno != ENOENT)
        return -1;
    if (rename(nowa, apl_katalog(a)) != 0)
        return -1;
    usun(stara);
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC | O_NOFOLLOW | O_CLOEXEC, 0644);
    ok = fd >= 0 && write(fd, wersja, strlen(wersja)) == (ssize_t)strlen(wersja) && fsync(fd) == 0;
    if (fd >= 0)
        close(fd);
    return ok && rename(tmp, plik) == 0 ? 0 : -1;
}

int apl_odswiez(struct apl_pobieranie *p)
{
    char adres[APL_ADRES_MAKS], nowa_w[APL_WERSJA_MAKS + 1], nowa[200], kat[200];
    int r;
    snprintf(kat, sizeof kat, SESJA_DOM "/.k1");
    mkdir(kat, 0755);
    snprintf(kat, sizeof kat, SESJA_DOM "/.k1/%s", p->a->obraz);
    mkdir(kat, 0755);
    wersja_z_dysku(p->a, p->wersja);
    if (!najnowsza(p, adres, nowa_w)) {
        if (p->wersja[0])
            loguj("aplikacja: bez odpowiedzi producenta — wersja z dysku %s", p->wersja);
        return p->wersja[0] ? APL_JEST : APL_BRAK;
    }
    if (strcmp(nowa_w, p->wersja) == 0) {
        loguj("aplikacja: wersja %s na dysku jest najnowsza — bez pobierania", p->wersja);
        return APL_JEST;
    }
    loguj("aplikacja: pobieram wersję %s (na dysku: %s)", nowa_w, p->wersja[0] ? p->wersja : "brak");
    r = pobierz(p, adres);
    if (r == APL_ZAMKNIJ)
        return APL_ZAMKNIJ;
    snprintf(nowa, sizeof nowa, SESJA_DOM "/.k1/%s/nowa", p->a->obraz);
    if (r == 0 && (r = rozpakuj_paczke(p->a, nowa)) != ROZP_OK)
        loguj("aplikacja: paczka wersji %s odrzucona (błąd %d)", nowa_w, r);
    if (r == 0 && zamien(p->a, nowa, nowa_w) == 0) {
        memcpy(p->wersja, nowa_w, sizeof nowa_w);
        loguj("aplikacja: wersja %s gotowa", p->wersja);
        return APL_JEST;
    }
    usun(nowa);
    unlink(PACZKA);
    wersja_z_dysku(p->a, p->wersja);
    if (p->wersja[0])
        loguj("aplikacja: zostaje wersja z dysku %s", p->wersja);
    return p->wersja[0] ? APL_JEST : APL_BRAK;
}
